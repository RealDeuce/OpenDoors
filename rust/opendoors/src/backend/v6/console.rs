use super::{failure, hooks, policy, sys, text, Session};
use crate::{
    console::Definition, Cell, DoorBuilder, EncodingErrors, Error, OperatorKey, Personality,
    PersonalityContext, PersonalityEvent, Rect, Result, StatusLine,
};
use std::{cell::RefCell, ffi::CString, marker::PhantomData, rc::Rc};

thread_local! {
    static REGISTERED:RefCell<Vec<Definition>>=const{RefCell::new(Vec::new())};
}
pub(super) struct Registration;
impl Drop for Registration {
    fn drop(&mut self) {
        drop(REGISTERED.take());
    }
}

fn name(s: &str) -> Result<CString> {
    if s.is_empty() || s.len() > 32 || !s.is_ascii() {
        return Err(Error::InvalidParameter("personality name"));
    }
    CString::new(s).map_err(|_| Error::InvalidParameter("personality name"))
}

// The public entry points use ODCALL. The callback slots always use the
// C convention, even on Win32 x86. Do not transmute function pointers.
unsafe extern "C" fn mps() {
    // SAFETY: Native startup delegates the component to us synchronously.
    unsafe { sys::ODMPSEnable() }
}
unsafe extern "C" fn opendoors(op: u8) {
    // SAFETY: Forward the operation unchanged to the built-in procedure.
    unsafe { sys::pdef_opendoors(op) }
}
unsafe extern "C" fn od_onerow(op: u8) {
    // SAFETY: Forward the operation unchanged to the built-in procedure.
    unsafe { sys::pdef_od_onerow(op) }
}
unsafe extern "C" fn ra(op: u8) {
    // SAFETY: Forward the operation unchanged to the built-in procedure.
    unsafe { sys::pdef_ra(op) }
}
unsafe extern "C" fn wildcat(op: u8) {
    // SAFETY: Forward the operation unchanged to the built-in procedure.
    unsafe { sys::pdef_wildcat(op) }
}
unsafe extern "C" fn pcboard(op: u8) {
    // SAFETY: Forward the operation unchanged to the built-in procedure.
    unsafe { sys::pdef_pcboard(op) }
}
type Proc = unsafe extern "C" fn(u8);
const BUILTINS: [(&str, Proc); 5] = [
    ("STANDARD", opendoors),
    ("OD_ONEROW", od_onerow),
    ("REMOTEACCESS", ra),
    ("WILDCAT", wildcat),
    ("PCBOARD", pcboard),
];
const CUSTOM: [Proc; 7] = [
    custom::<0>,
    custom::<1>,
    custom::<2>,
    custom::<3>,
    custom::<4>,
    custom::<5>,
    custom::<6>,
];

fn label(p: &Personality) -> &str {
    match p {
        Personality::Standard => "STANDARD",
        Personality::OneRow => "OD_ONEROW",
        Personality::RemoteAccess => "REMOTEACCESS",
        Personality::Wildcat => "WILDCAT",
        Personality::PcBoard => "PCBOARD",
        Personality::Named(s) => s,
    }
}

pub(super) fn prepare(config: &DoorBuilder) -> Result<sys::OD_PERSONALITY_PROC> {
    let list = &config.personalities;
    if list.len() > CUSTOM.len() {
        return Err(Error::InvalidParameter("personality capacity"));
    }
    for (i, p) in list.iter().enumerate() {
        name(&p.name)?;
        if p.rows.is_empty()
            || *p.rows.end() > 24
            || BUILTINS
                .iter()
                .any(|(s, _)| s.eq_ignore_ascii_case(&p.name))
            || list[..i]
                .iter()
                .any(|q| q.name.eq_ignore_ascii_case(&p.name))
        {
            return Err(Error::InvalidParameter("personality definition"));
        }
    }
    let default = config
        .personality
        .as_ref()
        .map(|p| {
            let s = label(p);
            BUILTINS
                .iter()
                .find(|(n, _)| n.eq_ignore_ascii_case(s))
                .map(|(_, f)| *f)
                .or_else(|| {
                    list.iter()
                        .position(|q| q.name.eq_ignore_ascii_case(s))
                        .map(|i| CUSTOM[i])
                })
                .ok_or(Error::InvalidParameter("default personality"))
        })
        .transpose()?;
    if !cfg!(windows) && (config.mps || default.is_some() || !list.is_empty()) {
        return Err(Error::Unsupported("Windows console personalities"));
    }
    Ok(default)
}
pub(super) unsafe fn install(
    ptr: *mut sys::tODControl,
    defs: Vec<Definition>,
    enabled: bool,
    default: sys::OD_PERSONALITY_PROC,
) -> Result<Registration> {
    // SAFETY: The session claim protects the static registration table.
    // V6 copies names and retains only static C callback pointers.
    unsafe {
        for (p, f) in defs.iter().zip(CUSTOM) {
            let id = name(&p.name)?;
            if sys::od_add_personality(id.as_ptr(), p.rows.start() + 1, p.rows.end() + 1, Some(f))
                == 0
            {
                return Err(failure("add personality", (*ptr).od_error));
            }
        }
        (*ptr).od_default_personality = default;
        if enabled {
            (*ptr).od_mps = Some(mps)
        }
    }
    REGISTERED.set(defs);
    Ok(Registration)
}

unsafe extern "C" fn custom<const I: usize>(op: u8) {
    hooks::protect(|| {
        let Some(handler) = REGISTERED.with_borrow(|list| list.get(I).map(|p| p.handler.clone()))
        else {
            return Ok(());
        };
        use PersonalityEvent::*;
        let event = match op as u32 {
            sys::PEROP_DISPLAY1..=sys::PEROP_DISPLAY8 => Display(policy::status(op.into())?),
            sys::PEROP_UPDATE1..=sys::PEROP_UPDATE8 => Update(policy::status((op - 10).into())?),
            sys::PEROP_INITIALIZE => Initialize,
            sys::PEROP_DEINITIALIZE => Deinitialize,
            sys::PEROP_CUSTOMKEY => {
                // SAFETY: C saved the key just before entering this callback.
                Hotkey(hooks::key(unsafe {
                    (*sys::od_control_get()).od_last_hot as u16
                }))
            }
            _ => return Err(Error::InvalidParameter("personality event")),
        };
        let mut ctx = PersonalityContext(Console {
            drawing: matches!(event, Display(_) | Update(_)),
            owner: PhantomData,
        });
        handler(event, &mut ctx)
    });
}

impl Session {
    pub(crate) fn set_personality(&mut self, p: Personality) -> Result<()> {
        let id = name(label(&p))?;
        // SAFETY: V6 reads the live terminated name synchronously.
        self.boolean("set personality", || unsafe {
            sys::od_set_personality(id.as_ptr())
        })
    }
    pub(crate) fn set_status_line(&mut self, line: StatusLine) -> Result<()> {
        // SAFETY: Only valid display selectors can be passed.
        self.command("status line", || unsafe {
            sys::od_set_statusline(line as i32)
        })
    }
    pub(crate) fn status_line(&mut self) -> Result<StatusLine> {
        // SAFETY: The BOOL slot holds an index, including eight for hidden.
        let index = self.call(|ptr| unsafe { (*ptr).od_current_statusline })?;
        policy::status(index as i16)
    }
    pub(crate) fn status_redraw_pending(&mut self) -> Result<bool> {
        // SAFETY: Copy one flag from the live session.
        self.call(|ptr| unsafe { (*ptr).od_update_status_now != 0 })
    }
    pub(crate) fn request_status_redraw(&mut self) -> Result<()> {
        // Reselecting the current line checks native console support.
        let line = self.status_line()?;
        self.set_status_line(line)?;
        // SAFETY: V6 consumes this request on its next kernel pass.
        self.call(|ptr| unsafe { (*ptr).od_update_status_now = 1 })
    }
    pub(crate) fn force_status_update(&mut self) -> Result<()> {
        let api = helpers()?;
        let line = self.status_line()?;
        self.set_status_line(line)?;
        // SAFETY: Only the session owner can enter the cooperative kernel.
        self.call(|_| unsafe { (api.update)() })
    }
}

fn helpers() -> Result<sys::ConsoleApi> {
    sys::CONSOLE_API.ok_or(Error::Unsupported("static Windows console"))
}

pub(crate) struct Console {
    drawing: bool,
    owner: PhantomData<Rc<()>>,
}

fn bounds(r: Rect) -> Result<([u8; 4], usize)> {
    if r.left > r.right || r.top > r.bottom || r.right >= 80 || r.bottom >= 25 {
        return Err(Error::InvalidParameter("console bounds"));
    }
    Ok((
        [r.left, r.top, r.right, r.bottom].map(|v| v as u8 + 1),
        usize::from((r.right - r.left + 1) * (r.bottom - r.top + 1)),
    ))
}

impl Console {
    pub(crate) fn available() -> bool {
        sys::CONSOLE_API.is_some()
    }
    fn screen(&self) -> Result<sys::ConsoleApi> {
        let api = helpers()?;
        if !self.drawing {
            return Err(Error::Unsupported("outside personality drawing"));
        }
        Ok(api)
    }
    pub(crate) fn add_key(&mut self, k: OperatorKey) -> Result<()> {
        let api = helpers()?;
        let w = hooks::word(k);
        // SAFETY: Synchronous console callback with exclusive table access.
        unsafe {
            let ptr = sys::od_control_get();
            let n = (*ptr).od_num_keys as usize;
            let keys = (*ptr).od_hot_key;
            if w == 0 || n >= 16 || keys[..n].contains(&(w as i16)) {
                return Err(Error::InvalidParameter("personality key"));
            }
            (api.add_key)(w);
        }
        Ok(())
    }
    pub(crate) fn remove_key(&mut self, k: OperatorKey) -> Result<bool> {
        let api = helpers()?;
        let w = hooks::word(k);
        // SAFETY: Restrict removal to entries without an application handler.
        unsafe {
            let ptr = sys::od_control_get();
            let mut keys = (*ptr)
                .od_hot_key
                .into_iter()
                .take((*ptr).od_num_keys as usize);
            let Some(i) = keys.position(|v| v as u16 == w) else {
                return Ok(false);
            };
            let f = (*ptr).od_hot_function[i];
            if f.is_some() {
                return Ok(false);
            }
            (api.remove_key)(w);
        }
        Ok(true)
    }
    pub(crate) fn user_age(&self) -> Result<Option<i32>> {
        let api = helpers()?;
        let mut buf = [0; 16];
        // SAFETY: Space for a signed decimal INT and terminator or '?'.
        unsafe { (api.age)(buf.as_mut_ptr()) }
        Ok(text::field(&buf, false, EncodingErrors::Strict)?
            .parse()
            .ok())
    }
    pub(crate) fn status_text(&self) -> Result<String> {
        let api = helpers()?;
        // SAFETY: Copy all 80 bytes in the exclusive personality callback.
        let buf = unsafe { *api.status };
        text::field(&buf, false, EncodingErrors::Strict)
    }
    pub(crate) fn set_status_text(&mut self, s: &str) -> Result<()> {
        let api = helpers()?;
        let buf = text::fixed(&text::encode(s, EncodingErrors::Strict)?, "status text")?;
        // SAFETY: The fully initialized array includes a terminator.
        unsafe { *api.status = buf }
        Ok(())
    }
    pub(crate) fn set_cursor(&mut self, row: u16, col: u16) -> Result<()> {
        let api = self.screen()?;
        let ([x, y, _, _], _) = bounds(Rect::new(col, row, col, row))?;
        // SAFETY: Coordinates are inside the active full screen.
        unsafe { (api.cursor)(x, y) }
        Ok(())
    }
    pub(crate) fn set_attribute(&mut self, a: u8) -> Result<()> {
        let api = self.screen()?;
        // SAFETY: All IBM attributes are valid.
        unsafe { (api.attribute)(a) }
        Ok(())
    }
    pub(crate) fn write_bytes(&mut self, bytes: &[u8]) -> Result<()> {
        let api = self.screen()?;
        let n = bytes
            .len()
            .try_into()
            .map_err(|_| Error::InvalidParameter("console output length"))?;
        // SAFETY: Counted output borrows exactly n bytes for the call.
        unsafe { (api.display)(bytes.as_ptr().cast(), n) }
        Ok(())
    }
    pub(crate) fn read_cells(&self, r: Rect) -> Result<Vec<Cell>> {
        let api = self.screen()?;
        let ([x, y, a, b], n) = bounds(r)?;
        let mut words = vec![0u16; n];
        // SAFETY: Bounded nonempty rectangle with one aligned WORD per cell.
        if unsafe { (api.read)(x, y, a, b, words.as_mut_ptr().cast()) } == 0 {
            return Err(Error::Unsupported("console read"));
        }
        Ok(words
            .into_iter()
            .map(|w| {
                let [ch, attribute] = w.to_ne_bytes();
                Cell {
                    character: text::character(ch),
                    attribute,
                }
            })
            .collect())
    }
    pub(crate) fn write_cells(&mut self, r: Rect, cells: &[Cell]) -> Result<()> {
        let api = self.screen()?;
        let ([x, y, a, b], n) = bounds(r)?;
        if cells.len() != n {
            return Err(Error::InvalidParameter("console cell count"));
        }
        let mut words = cells
            .iter()
            .map(|c| {
                Ok(u16::from_ne_bytes([
                    text::encode_char(c.character, EncodingErrors::Strict)?,
                    c.attribute,
                ]))
            })
            .collect::<Result<Vec<_>>>()?;
        // SAFETY: Exactly n aligned WORDs, valid through the synchronous copy.
        if unsafe { (api.write)(x, y, a, b, words.as_mut_ptr().cast()) } == 0 {
            return Err(Error::Unsupported("console write"));
        }
        Ok(())
    }
}
