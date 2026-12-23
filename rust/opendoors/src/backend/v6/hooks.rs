use super::{notifications, sys, text, Session};
use crate::{
    ChatDecision, EncodingErrors, Error, Hooks, MissingFile, OperatorKey, OperatorKeys, Result,
};
use std::{
    cell::RefCell,
    ffi::{c_char, CStr},
    panic::{catch_unwind, AssertUnwindSafe},
    rc::Rc,
    sync::{Arc, Mutex},
};

type Handler = Rc<dyn Fn()>;
type Binding = Option<(OperatorKey, Handler)>;
type FrameHandler = Arc<dyn Fn() + Send + Sync>;

// Only the Windows GUI menu callbacks run on another thread. Native
// console events stay on the owner thread, including keyboard dispatch.
static FRAME: Mutex<[Option<FrameHandler>; 2]> = Mutex::new([None, None]);
thread_local! {
    static HOOKS:RefCell<Option<Rc<Hooks>>>=const{RefCell::new(None)};
    static KEYS:RefCell<[Binding;16]>=const{RefCell::new([const{None};16])};
}
static FAILURE: Mutex<Option<Error>> = Mutex::new(None);

pub(super) struct Registration;
impl Drop for Registration {
    fn drop(&mut self) {
        // A binding's thread-local session can outlive these slots at thread exit.
        let hooks = HOOKS.try_with(RefCell::take);
        let keys = KEYS.try_with(RefCell::take);
        let frame = std::mem::take(&mut *FRAME.lock().unwrap());
        drop((hooks, keys, frame));
    }
}

pub(super) fn protect<T>(run: impl FnOnce() -> Result<T>) -> Option<T> {
    let error = match catch_unwind(AssertUnwindSafe(run)) {
        Ok(Ok(value)) => return Some(value),
        Ok(Err(e)) => e,
        Err(payload) => {
            // A user-defined panic payload can itself panic on destruction.
            if let Err(second) = catch_unwind(AssertUnwindSafe(|| drop(payload))) {
                std::mem::forget(second);
            }
            Error::CallbackPanicked
        }
    };
    FAILURE.lock().unwrap().get_or_insert(error);
    None
}

fn dispatch<T>(work: impl FnOnce(&Hooks) -> Result<T>) -> Option<T> {
    protect(|| {
        let hooks = HOOKS.try_with(|slot| slot.borrow().clone()).ok().flatten();
        hooks.as_deref().map(work).transpose()
    })
    .flatten()
}

pub(super) fn take_error() -> Result<()> {
    FAILURE.lock().unwrap().take().map_or(Ok(()), Err)
}

fn signal(get: impl FnOnce(&Hooks) -> &Option<crate::Hook>) {
    dispatch(|h| {
        if let Some(callback) = get(h) {
            callback();
        }
        Ok(())
    });
}

pub(super) fn ending() {
    signal(|h| &h.before_exit)
}
unsafe extern "C" fn kernel() {
    signal(|h| &h.kernel)
}
fn frame(i: usize) {
    protect(|| {
        let handler = FRAME.lock().unwrap()[i].clone();
        if let Some(f) = handler {
            f();
        }
        Ok(())
    });
}
unsafe extern "C" fn help() {
    frame(0)
}
unsafe extern "C" fn configure() {
    frame(1)
}
unsafe extern "C" fn shell() {
    signal(|h| &h.before_shell)
}
unsafe extern "C" fn returned() {
    signal(|h| &h.after_shell)
}

unsafe extern "C" fn start() {
    // SAFETY: Synchronous V6 application-thread callback. Only the chat
    // flag may need changing, after the application has made its decision.
    unsafe {
        notifications::start();
        if dispatch(|h| Ok(h.before_chat.as_ref().map_or(ChatDecision::Enter, |f| f())))
            != Some(ChatDecision::Enter)
        {
            (*sys::od_control_get()).od_chat_active = 0;
        }
    }
}
unsafe extern "C" fn end() {
    // SAFETY: Delegate the native after-chat notification before user code.
    unsafe { notifications::end() };
    signal(|h| &h.after_chat)
}
unsafe extern "C" fn time(p: *mut c_char) {
    if p.is_null() {
        return;
    }
    // SAFETY: Time messages are terminated for the callback's lifetime.
    unsafe { notifications::time(p) };
    dispatch(|h| {
        if let Some(f) = &h.time_message {
            // SAFETY: Copy the message before invoking application code.
            let bytes = unsafe { CStr::from_ptr(p) }.to_bytes();
            f(&bytes
                .iter()
                .copied()
                .map(text::character)
                .collect::<String>())
        }
        Ok(())
    });
}
unsafe extern "C" fn local(k: i16) {
    dispatch(|h| {
        if let Some(f) = &h.local_input {
            f(key(k as u16))
        }
        Ok(())
    });
}
unsafe extern "C" fn missing() {
    let handled = dispatch(|h| {
        let action = h
            .missing_file
            .as_ref()
            .map_or(MissingFile::Continue, |f| f());
        // SAFETY: Exclusive startup callback. Both fixed arrays are
        // validated before any part of a custom login is committed.
        unsafe {
            let ptr = sys::od_control_get();
            match action {
                MissingFile::Continue => {}
                MissingFile::Local => (*ptr).od_force_local = 1,
                MissingFile::Custom(c) => {
                    if c.name.is_empty() || !(1..=1440).contains(&c.minutes) {
                        return Err(Error::InvalidParameter("custom login"));
                    }
                    let name = text::fixed(
                        &text::encode(&c.name, EncodingErrors::Strict)?,
                        "caller name",
                    )?;
                    let location = text::fixed(
                        &text::encode(&c.location, EncodingErrors::Strict)?,
                        "location",
                    )?;
                    (*ptr).user_name = name;
                    (*ptr).user_location = location;
                    (*ptr).user_security = c.security;
                    (*ptr).user_timelimit = c.minutes as i16;
                    (*ptr).user_ansi = c.graphics.ansi.into();
                    (*ptr).user_avatar = c.graphics.avatar.into();
                    (*ptr).user_rip = c.graphics.rip.into();
                    (*ptr).baud = c.baud;
                    (*ptr).od_info_type = sys::CUSTOM as u8;
                }
            }
        }
        Ok(())
    });
    if handled.is_none() {
        // SAFETY: Return control from failed validation via local startup,
        // avoiding a fatal V6 exit. Session::start reports the stored error.
        unsafe {
            let ptr = sys::od_control_get();
            (*ptr).od_force_local = 1;
            (*ptr).od_disable |= sys::DIS_NAME_PROMPT as u16;
        }
    }
}

pub(super) unsafe fn install(
    ptr: *mut sys::tODControl,
    mut h: Hooks,
    notify: bool,
) -> Registration {
    if notify {
        notifications::enable()
    }
    // SAFETY: Only static entry points are stored in the control block.
    unsafe {
        if h.kernel.is_some() {
            (*ptr).od_ker_exec = Some(kernel)
        }
        if h.help.is_some() {
            (*ptr).od_help_callback = Some(help)
        }
        if h.configure.is_some() {
            (*ptr).od_config_callback = Some(configure)
        }
        if h.before_shell.is_some() {
            (*ptr).od_cbefore_shell = Some(shell)
        }
        if h.after_shell.is_some() {
            (*ptr).od_cafter_shell = Some(returned)
        }
        if h.local_input.is_some() {
            (*ptr).od_local_input = Some(local)
        }
        if h.missing_file.is_some() {
            (*ptr).od_no_file_func = Some(missing)
        }
        if notify || h.before_chat.is_some() {
            (*ptr).od_cbefore_chat = Some(start)
        }
        if notify || h.after_chat.is_some() {
            (*ptr).od_cafter_chat = Some(end)
        }
        if notify || h.time_message.is_some() {
            (*ptr).od_time_msg_func = Some(time)
        }
    }
    *FRAME.lock().unwrap() = [
        h.help.take().map(Arc::from),
        h.configure.take().map(Arc::from),
    ];
    HOOKS.set(Some(Rc::new(h)));
    Registration
}

pub(super) fn key(code: u16) -> OperatorKey {
    let [scan, ascii] = code.to_be_bytes();
    OperatorKey { scan, ascii }
}
pub(super) fn word(key: OperatorKey) -> u16 {
    u16::from_be_bytes([key.scan, key.ascii])
}

// Personalities can clear od_last_hot before V6 calls the function or
// swap entries on removal. Bind each callback to a stable Rust slot.
unsafe extern "C" fn hot<const I: usize>() {
    protect(|| {
        let entry = KEYS
            .try_with(|slots| slots.borrow()[I].clone())
            .ok()
            .flatten();
        if let Some((_, f)) = entry {
            f()
        }
        Ok(())
    });
}
const HOT: [unsafe extern "C" fn(); 16] = [
    hot::<0>, hot::<1>, hot::<2>, hot::<3>, hot::<4>, hot::<5>, hot::<6>, hot::<7>, hot::<8>,
    hot::<9>, hot::<10>, hot::<11>, hot::<12>, hot::<13>, hot::<14>, hot::<15>,
];

impl Session {
    pub(crate) fn check_callbacks(&mut self) -> Result<()> {
        take_error()
    }
    pub(crate) fn operator_keys(&mut self) -> Result<OperatorKeys> {
        // SAFETY: Copy packed bindings by value.
        self.call(|ptr| unsafe {
            OperatorKeys {
                chat: key((*ptr).key_chat),
                shell: key((*ptr).key_dosshell),
                return_to_bbs: key((*ptr).key_drop2bbs),
                hangup: key((*ptr).key_hangup),
                keyboard_toggle: key((*ptr).key_keyboardoff),
                less_time: key((*ptr).key_lesstime),
                lockout: key((*ptr).key_lockout),
                more_time: key((*ptr).key_moretime),
                status: (*ptr).key_status.map(key),
                sysop_next: key((*ptr).key_sysopnext),
            }
        })
    }
    pub(crate) fn set_operator_keys(&mut self, k: OperatorKeys) -> Result<()> {
        // SAFETY: Exclusive scalar assignments to the active session.
        self.call(|ptr| unsafe {
            (*ptr).key_chat = word(k.chat);
            (*ptr).key_dosshell = word(k.shell);
            (*ptr).key_drop2bbs = word(k.return_to_bbs);
            (*ptr).key_hangup = word(k.hangup);
            (*ptr).key_keyboardoff = word(k.keyboard_toggle);
            (*ptr).key_lesstime = word(k.less_time);
            (*ptr).key_lockout = word(k.lockout);
            (*ptr).key_moretime = word(k.more_time);
            (*ptr).key_status = k.status.map(word);
            (*ptr).key_sysopnext = word(k.sysop_next);
        })
    }
    pub(crate) fn hotkeys(&mut self) -> Result<Vec<OperatorKey>> {
        // SAFETY: Copy the fixed table before taking its active prefix.
        self.call(|ptr| unsafe {
            (*ptr)
                .od_hot_key
                .into_iter()
                .take((*ptr).od_num_keys as usize)
                .map(|k| key(k as u16))
                .collect()
        })
    }
    pub(crate) fn last_hotkey(&mut self) -> Result<Option<OperatorKey>> {
        // SAFETY: A single scalar read from the live control block.
        let k = self.call(|ptr| unsafe { (*ptr).od_last_hot })?;
        Ok((k != 0).then(|| key(k as u16)))
    }
    pub(crate) fn bind_key(&mut self, k: OperatorKey, f: Handler) -> Result<()> {
        let active = self.hotkeys()?;
        if active.len() == 16 || word(k) == 0 || active.contains(&k) {
            return Err(Error::InvalidParameter("operator key"));
        }
        // SAFETY: The count fits both native tables and no kernel call
        // occurs between checking it and publishing the updated count.
        self.call(|ptr| unsafe {
            KEYS.with_borrow_mut(|slots| {
                let slot = slots
                    .iter()
                    .position(|v| v.is_none())
                    .ok_or(Error::InvalidParameter("operator key slots"))?;
                let n = active.len();
                slots[slot] = Some((k, f));
                (*ptr).od_hot_key[n] = word(k) as i16;
                (*ptr).od_hot_function[n] = Some(HOT[slot]);
                (*ptr).od_num_keys = (n + 1) as u8;
                Ok(())
            })
        })?
    }
    pub(crate) fn unbind_key(&mut self, k: OperatorKey) -> Result<bool> {
        let active = self.hotkeys()?;
        let Some(i) = active.iter().position(|s| *s == k) else {
            return Ok(false);
        };
        // SAFETY: Match ODStatRemoveKey's swap with the last entry.
        // Release application state only outside the registry borrow.
        let removed = self.call(|ptr| unsafe {
            KEYS.with_borrow_mut(|slots| {
                let found = slots
                    .iter_mut()
                    .find(|v| matches!(v,Some((s,_)) if *s==k))?;
                let n = active.len() - 1;
                (*ptr).od_hot_key[i] = (*ptr).od_hot_key[n];
                (*ptr).od_hot_function[i] = (*ptr).od_hot_function[n];
                (*ptr).od_hot_key[n] = 0;
                (*ptr).od_hot_function[n] = None;
                (*ptr).od_num_keys = n as u8;
                found.take()
            })
        })?;
        Ok(removed.is_some())
    }
}
