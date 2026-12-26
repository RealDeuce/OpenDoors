mod bitmap;
pub(crate) use bitmap::BitmapHandle;
mod caller;
mod canvas;
pub(crate) use canvas::Grid;
mod communications;
mod configuration;
mod console;
pub(crate) use console::Console;
mod editor;
pub(crate) use editor::edit_multiline;
mod hooks;
mod input;
mod metadata;
mod native_args;
mod notifications;
mod output;
mod policy;
mod popup;
mod process;
mod prompts;
pub(crate) use process::split_before_init;
mod records;
mod screen;
#[cfg(feature = "binding")]
pub(crate) use screen::WindowHandle;
mod services;
pub(crate) use records::SavedCaller;
pub(crate) use services::{Editor, FileTicket};
mod text;

use crate::{
    DoorBuilder, Encoding, EncodingErrors, Error, GraphicsMode, Result, TelnetBinary, TelnetStatus,
};
pub(crate) use input::Wait;
use opendoors_sys as sys;
pub(crate) use screen::{with_window, LocalSnapshot, Snapshot};
use std::ptr::NonNull;
use std::sync::atomic::{AtomicBool, Ordering};
pub(crate) use text::{character, cp437_byte, encode, fit_text};

const VERSION: u32 = sys::OD_VERSION;
pub(crate) fn is_stream_socket(handle: usize) -> bool {
    // SAFETY: The query takes a numeric handle by value, has no session
    // dependency and retains neither resources nor pointers.
    unsafe { sys::od_is_stream_socket(handle) != 0 }
}

pub(crate) const HEADER_VERSION: (u8, u8, u8) = (
    ((VERSION >> 8) & 15) as u8,
    ((VERSION >> 4) & 15) as u8,
    (VERSION & 15) as u8,
);

#[cfg(unix)]
pub(crate) fn notify_hangup() {
    // SAFETY: This operation only sets a lock-free flag, independent of session state.
    unsafe { sys::od_notify_hangup() }
}

// V6 can initiate shutdown from inside any cooperative call. The hook is
// process-lifetime, cannot unwind and never reaches back into a Rust borrow.
static EXITING: AtomicBool = AtomicBool::new(false);

static EXIT_INFO: std::sync::OnceLock<crate::ExitInfo> = std::sync::OnceLock::new();

pub(crate) fn writeback_info() -> Option<crate::WritebackInfo> {
    use crate::WritebackIssue;
    let mut path = std::ptr::null();
    let (mut issue, mut reason) = (0, 0);
    // SAFETY: All outputs are valid and the native result is published atomically.
    let code = unsafe { sys::od_get_writeback_info(&mut path, &mut issue, &mut reason) };
    if code < 0 {
        return None;
    }
    let path = (!path.is_null()).then(|| {
        // SAFETY: A published path is a process-lifetime, immutable C string.
        let bytes = unsafe { std::ffi::CStr::from_ptr(path) };
        #[cfg(unix)]
        {
            use std::os::unix::ffi::OsStrExt;
            std::path::PathBuf::from(std::ffi::OsStr::from_bytes(bytes.to_bytes()))
        }
        #[cfg(windows)]
        std::path::PathBuf::from(bytes.to_string_lossy().into_owned())
    });
    Some(crate::WritebackInfo {
        code,
        issue: match issue as u32 {
            sys::OD_WRITEBACK_OK => WritebackIssue::None,
            sys::OD_WRITEBACK_STALE => WritebackIssue::Stale,
            _ => WritebackIssue::Io,
        },
        path,
        system_error: (reason != 0).then_some(reason),
    })
}

pub(crate) fn writeback_error() -> Option<i32> {
    // SAFETY: This only loads the process-wide atomic result.
    let code = unsafe { sys::od_get_writeback_error() };
    (code >= 0).then_some(code)
}

pub(crate) fn exit_info() -> Option<crate::ExitInfo> {
    EXIT_INFO.get().copied()
}

unsafe extern "C" fn before_exit() {
    EXITING.store(true, Ordering::Release);
    use crate::ExitReason;
    // SAFETY: The owner is inside the native exit hook. This accessor only
    // reads immutable, process-lifetime storage published before the hook.
    if let Some(v) = unsafe { sys::od_get_exit_info().as_ref() } {
        let _ = EXIT_INFO.set(crate::ExitInfo {
            reason: match u32::from(v.reason) {
                sys::OD_EXIT_EXPLICIT => ExitReason::Explicit,
                sys::OD_EXIT_CARRIER_LOST => ExitReason::CarrierLost,
                sys::OD_EXIT_HANGUP => ExitReason::Hangup,
                sys::OD_EXIT_TIME_EXPIRED => ExitReason::TimeExpired,
                sys::OD_EXIT_INACTIVITY => ExitReason::Inactivity,
                sys::OD_EXIT_RETURN_TO_BBS => ExitReason::ReturnToBbs,
                sys::OD_EXIT_DOOR_LIMIT => ExitReason::DoorLimit,
                _ => ExitReason::Unknown,
            },
            errorlevel: v.errorlevel,
            hangup: v.hangup != 0,
            minutes_remaining: v.minutes_remaining,
            ansi: v.ansi != 0,
            rip: v.rip != 0,
        });
    }
    notifications::ending();
    hooks::ending();
}

pub(crate) struct Session {
    // NonNull keeps the unique owner !Send + !Sync. No Rust reference to
    // foreign storage may live across an API call, including a blocking one.
    control: NonNull<sys::tODControl>,
    errors: EncodingErrors,
    decoder: input::Decoder,
    popups: u8,
    logging: bool,
    lost: bool,
    #[cfg(windows)]
    window_icon: Option<crate::WindowIcon>,
    _config_path: Option<std::ffi::CString>,
    _device: Option<std::fs::File>,
    _hooks: hooks::Registration,
    _console: console::Registration,
    prompts: Vec<prompts::Message>,
}

impl Session {
    pub(crate) fn start(config: DoorBuilder) -> Result<Self> {
        let config = config.resolve()?;
        if matches!(config.capacity, Some(0 | u16::MAX)) {
            return Err(Error::InvalidParameter("input capacity"));
        }
        if let Some(policy) = config.policy {
            policy.validate()?;
        }
        let arguments = native_args::Setup::prepare(&config)?;
        let metadata = metadata::Setup::prepare(&config)?;
        let configuration = configuration::Setup::prepare(&config)?;
        let command = communications::prepare(&config)?;
        let messages = prompts::Message::prepare(&config)?;
        let setup = caller::Setup::prepare(&config)?;
        let personality = console::prepare(&config)?;
        SavedCaller::check_companions(&config)?;
        if !sys::try_claim_session() {
            return Err(Error::AlreadyInitialized);
        }
        // SAFETY: We hold the sole initialization claim. The control object
        // belongs to the library for its entire loaded lifetime. Access packed
        // fields by value and retain only a static callback.
        unsafe {
            let control = NonNull::new(sys::od_control_get()).ok_or(Error::SessionEnded)?;
            let ptr = control.as_ptr();
            metadata.install(ptr, &config);
            policy::startup(ptr, &config);
            communications::startup(ptr, &config, command);
            if let Some(style) = config.style {
                popup::colors(ptr, style);
            }
            (*ptr).od_prog_name = setup.name;
            (*ptr).od_prog_version = setup.version;
            if sys::od_set_dropfile_path(setup.path.as_ptr()) == 0 {
                return Err(Error::Initialization);
            }
            (*ptr).od_maxtime = setup.maximum;
            (*ptr).od_color_names = setup.color_names;
            if let Some(port) = config.port {
                if sys::od_set_port(port.into()) == 0 {
                    return Err(Error::Initialization);
                }
            }
            if let Some(enabled) = config.eight_bit {
                if sys::od_set_user_8bit(enabled.into()) == 0 {
                    return Err(Error::Initialization);
                }
            }
            if !config.local && config.baud != 0 {
                (*ptr).baud = config.baud;
            }
            if config.connect_speed != 0 {
                (*ptr).od_connect_speed = config.connect_speed;
            }
            if let Some(node) = config.node {
                (*ptr).od_node = node;
            }
            if let Some(encoding) = config.encoding {
                (*ptr).od_cp437_to_utf8_out = (encoding == Encoding::Utf8).into();
            }
            let set_fallback = |mode| {
                let rx = matches!(mode, TelnetBinary::Receive | TelnetBinary::Both);
                let tx = matches!(mode, TelnetBinary::Transmit | TelnetBinary::Both);
                sys::od_set_telnet_binary_fallback(rx.into(), tx.into()) != 0
            };
            if config.telnet_binary.is_some_and(|mode| !set_fallback(mode)) {
                return Err(Error::Initialization);
            }
            (*ptr).od_before_exit = Some(before_exit);
            if let Some(log) = setup.log {
                (*ptr).od_logfile_name = log;
            }
            if let Some(path) = setup.registry {
                // Configuration copies the path before initialization.
                if sys::od_reserve_configure(path.as_ptr()) == 0 {
                    return Err(Error::Initialization);
                }
            }
            let console = console::install(ptr, config.personalities, config.mps, personality)?;
            configuration.install(ptr, &config.configuration);
            let registration = hooks::install(ptr, config.hooks, config.notifications);
            if config.local {
                // DIS_INFOFILE also skips the V6 forced-local defaults.
                // Set them here so an inherited BBSDEV_DRP cannot override
                // the caller's explicit request to run locally.
                (*ptr).od_force_local = 1;
                // Match V6's forced-local stdio fallback. Native display
                // startup (or explicitly disabling it) resets this to zero.
                #[cfg(unix)]
                {
                    (*ptr).baud = 1;
                    if config.encoding.is_none() && text::local_utf8() {
                        (*ptr).od_cp437_to_utf8_out = 1;
                    }
                }
                (*ptr).user_ansi = 1;
                (*ptr).user_timelimit = 60;
                (*ptr).od_disable |= sys::DIS_INFOFILE as sys::WORD;
            }
            if config.silent {
                (*ptr).od_silent_mode = 1;
                (*ptr).od_disable |= sys::DIS_NAME_PROMPT as sys::WORD;
            }
            (*ptr).od_error = 0;
            if let Some(arguments) = arguments {
                if let Err(error) = arguments.parse(ptr) {
                    configuration.finish();
                    return Err(error);
                }
            }
            // Explicit choices outlive native parsing and file processing.
            // The C library snapshots just the fields marked here.
            let v = &config.launcher;
            if v.telnet_binary.is_some_and(|mode| !set_fallback(mode)) {
                configuration.finish();
                return Err(Error::Initialization);
            }
            let mut mask = 0;
            if let Some(name) = setup.username {
                (*ptr).user_name = name;
                mask |= sys::OD_OVERRIDE_USERNAME;
            }
            if let Some(location) = setup.location {
                (*ptr).user_location = location;
                mask |= sys::OD_OVERRIDE_LOCATION;
            }
            if let Some(name) = setup.bbs_name {
                (*ptr).system_name = name;
                mask |= sys::OD_OVERRIDE_BBSNAME;
            }
            if let Some(columns) = v.columns {
                (*ptr).user_screenwidth = columns;
                mask |= sys::OD_OVERRIDE_COLUMNS;
            }
            if let Some(rows) = v.rows {
                (*ptr).user_screen_length = rows;
                mask |= sys::OD_OVERRIDE_ROWS;
            }
            if let Some(level) = v.security {
                (*ptr).user_security = level;
                mask |= sys::OD_OVERRIDE_SECURITY;
            }
            if let Some(minutes) = setup.minutes {
                (*ptr).user_timelimit = minutes;
                mask |= sys::OD_OVERRIDE_TIMELEFT;
            }
            if let Some(mode) = v.graphics {
                (*ptr).user_ansi = (mode != GraphicsMode::Off).into();
                (*ptr).user_avatar = (mode == GraphicsMode::Avatar).into();
                (*ptr).user_rip = (mode == GraphicsMode::Rip).into();
                mask |= sys::OD_OVERRIDE_GRAPHICS;
            }
            if let Some(encoding) = v.encoding {
                (*ptr).od_cp437_to_utf8_out = (encoding == Encoding::Utf8).into();
                mask |= sys::OD_OVERRIDE_ENCODING;
            }
            if let Some(node) = v.node {
                (*ptr).od_node = node;
                mask |= sys::OD_OVERRIDE_NODE;
            }
            if let Some(silent) = v.silent {
                (*ptr).od_silent_mode = silent.into();
                mask |= sys::OD_OVERRIDE_SILENT;
            }
            if v.max_time.is_some() {
                (*ptr).od_maxtime = setup.maximum;
                mask |= sys::OD_OVERRIDE_TIME;
            }
            if v.drop_file.is_some() {
                if sys::od_set_dropfile_path(setup.path.as_ptr()) == 0 {
                    configuration.finish();
                    return Err(Error::Initialization);
                }
                mask |= sys::OD_OVERRIDE_DROP;
            }
            if v.local {
                mask |= sys::OD_OVERRIDE_LOCAL;
            }
            if v.inherited.is_some() || config.override_endpoint {
                mask |= sys::OD_OVERRIDE_CONNECTION;
            }
            if mask != 0 && sys::od_set_overrides(mask as sys::WORD) == 0 {
                configuration.finish();
                return Err(Error::Initialization);
            }
            if let Some(record) = &config.record {
                sys::od_init_from(record.saved.0);
            } else {
                sys::od_init();
            }
            let config_path = configuration.finish();
            let device = config.endpoint.and_then(|endpoint| {
                endpoint.after_init(
                    u32::from((*ptr).od_com_method) == sys::COM_SOCKET
                        && ((*ptr).od_error != sys::ERR_GENERALFAILURE as sys::INT16
                            || EXITING.load(Ordering::Acquire)),
                )
            });
            if EXITING.load(Ordering::Acquire) {
                return Err(Error::SessionEnded);
            }
            // Returning V6 synchronization and presentation startup failures
            // set ERR_GENERALFAILURE. Other diagnostics may be nonfatal.
            if (*ptr).od_error == sys::ERR_GENERALFAILURE as sys::INT16 {
                return Err(Error::Initialization);
            }
            // Keep wire bytes intact for the binding's strict or lossy decoder.
            sys::od_set_input_utf8(0);
            if let Some(style) = config.style {
                (*ptr).od_box_chars = popup::glyphs(style.border);
            }
            if (*ptr).od_info_type == sys::NO_DOOR_FILE as u8 && v.graphics.is_none() {
                if let Some(g) = config.graphics {
                    (*ptr).user_ansi = g.ansi.into();
                    (*ptr).user_avatar = g.avatar.into();
                    (*ptr).user_rip = g.rip.into();
                }
            }
            let mut session = Self {
                control,
                errors: config.encoding_errors,
                decoder: input::Decoder::default(),
                popups: 0,
                logging: setup.log.is_some(),
                lost: false,
                #[cfg(windows)]
                window_icon: config.window.and_then(|w| w.icon),
                _config_path: config_path,
                _device: device,
                _hooks: registration,
                _console: console,
                prompts: Vec::new(),
            };
            session.check_callbacks()?;
            if let Some(policy) = config.policy {
                session.set_session_policy(policy)?;
            }
            if let Some(policy) = setup.inactivity {
                session.apply_inactivity(policy)?;
            }
            for message in messages {
                session.install_message(message)?;
            }
            if session.logging && !config.defer_log {
                session.open_log()?;
            }
            Ok(session)
        }
    }

    // Each operation may enter the native library once. A cooperative
    // shutdown can invalidate the session before the native call returns.
    fn call<T>(&mut self, operation: impl FnOnce(*mut sys::tODControl) -> T) -> Result<T> {
        if EXITING.load(Ordering::Acquire) {
            return Err(Error::SessionEnded);
        }
        let result = operation(self.control.as_ptr());
        if EXITING.load(Ordering::Acquire) {
            return Err(Error::SessionEnded);
        }
        Ok(result)
    }

    pub(crate) fn telnet_binary(&mut self) -> Result<Option<TelnetStatus>> {
        let (mut rx, mut tx, mut reported) = (0, 0, 0);
        // SAFETY: Distinct writable slots live through this synchronous query.
        let result = self.boolean("Telnet status", || unsafe {
            sys::od_get_telnet_binary(&mut rx, &mut tx, &mut reported)
        });
        if matches!(result, Err(Error::Unsupported(_))) {
            return Ok(None);
        }
        result?;
        Ok(Some(TelnetStatus {
            mode: match (rx != 0, tx != 0) {
                (false, false) => TelnetBinary::None,
                (true, false) => TelnetBinary::Receive,
                (false, true) => TelnetBinary::Transmit,
                (true, true) => TelnetBinary::Both,
            },
            reported: reported != 0,
        }))
    }

    pub(crate) fn unsolicited_output(&mut self, enable: bool) -> Result<bool> {
        // SAFETY: The global diagnostic slot is valid even when the resume
        // dispatches a nested shutdown. The BOOL is the old setting.
        let (previous, code) = self.call(|ptr| unsafe {
            (*ptr).od_error = 0;
            let old = sys::od_enable_unsolicited_output(enable.into());
            (old, (*ptr).od_error)
        })?;
        if code != 0 {
            return Err(failure("unsolicited output", code));
        }
        Ok(previous != 0)
    }

    pub(crate) fn restore_unsolicited_output(&mut self, previous: bool) -> Result<()> {
        // There is nothing to restore after shutdown. Resuming a live
        // session can itself run the kernel and must still report errors.
        if EXITING.load(Ordering::Acquire) {
            return Ok(());
        }
        self.unsolicited_output(previous).map(|_| ())
    }

    pub(crate) fn set_door_time_limit(&mut self, limit: u32, warning: u32) -> Result<()> {
        // SAFETY: boolean enforces exclusive access to an active session.
        self.boolean("door time limit", || unsafe {
            sys::od_set_door_time_limit(limit, warning)
        })
    }

    pub(crate) fn set_silent(&mut self, silent: bool) -> Result<()> {
        // SAFETY: boolean enforces exclusive access to an active session.
        self.boolean("silent mode", || unsafe {
            sys::od_set_silent(silent.into())
        })
    }

    pub(crate) fn poll(&mut self) -> Result<()> {
        // SAFETY: call enforces exclusive access to an active session.
        self.call(|_| unsafe { sys::od_kernel() })
    }

    pub(crate) fn close(&mut self, hangup: bool) -> Result<()> {
        self.shutdown(crate::Shutdown { code: 0, hangup })
    }

    pub(crate) fn shutdown(&mut self, options: crate::Shutdown) -> Result<()> {
        if EXITING.swap(true, Ordering::AcqRel) {
            return hooks::take_error();
        }
        // SAFETY: This is the sole transition to closing. The stored pointer
        // remains valid for direct reads after native shutdown. Clear stale
        // diagnostics so only errors reported during cleanup are surfaced.
        let code = unsafe {
            (*self.control.as_ptr()).od_error = 0;
            // Explicit cleanup, including Drop, always returns to Rust.
            (*self.control.as_ptr()).od_noexit = 1;
            sys::od_exit(options.code, options.hangup.into());
            (*self.control.as_ptr()).od_error
        };
        let cleanup = if code == 0 {
            Ok(())
        } else {
            Err(Error::Native {
                operation: "shutdown",
                code: code.into(),
            })
        };
        crate::builder::combine(hooks::take_error(), cleanup)
    }
}

impl Drop for Session {
    fn drop(&mut self) {
        let _ = self.close(false);
    }
}

fn failure(operation: &'static str, code: i16) -> Error {
    match code as u32 {
        sys::ERR_PARAMETER => Error::InvalidParameter(operation),
        sys::ERR_NOGRAPHICS => Error::NoAnsi,
        sys::ERR_NOREMOTE => Error::Unsupported("no remote connection"),
        sys::ERR_UNSUPPORTED => Error::Unsupported(operation),
        _ => Error::Native {
            operation,
            code: code.into(),
        },
    }
}

fn milliseconds(duration: std::time::Duration) -> Result<u32> {
    let rounded = duration.as_nanos().div_ceil(1_000_000);
    if rounded >= u128::from(sys::OD_NO_TIMEOUT) {
        return Err(Error::InvalidParameter("timeout"));
    }
    Ok(rounded as u32)
}

impl Session {
    fn checked(
        &mut self,
        name: &'static str,
        op: impl FnOnce() -> Option<sys::BOOL>,
    ) -> Result<()> {
        // SAFETY: The global diagnostics field stays allocated across shutdown.
        // A boolean return is authoritative. Some void operations report
        // errors only by changing the field during this call.
        let (status, code) = self.call(|ptr| unsafe {
            (*ptr).od_error = 0;
            let status = op();
            (status, (*ptr).od_error)
        })?;
        if status.map_or(code == 0, |ok| ok != 0) {
            Ok(())
        } else {
            Err(failure(name, code))
        }
    }
    fn boolean(&mut self, name: &'static str, op: impl FnOnce() -> sys::BOOL) -> Result<()> {
        self.checked(name, || Some(op()))
    }
    fn command(&mut self, name: &'static str, op: impl FnOnce()) -> Result<()> {
        self.checked(name, || {
            op();
            None
        })
    }
}

#[derive(Clone)]
pub(crate) struct ChatFlag(NonNull<sys::tODControl>);
impl Session {
    pub(crate) fn chat_flag(&self) -> ChatFlag {
        ChatFlag(self.control)
    }
}
impl ChatFlag {
    pub(crate) fn active(&self) -> bool {
        // SAFETY: NonNull confines this token to the application thread.
        // The V6 control block has static storage and the exit hook disables
        // the token before cleanup. This read never reenters the library.
        !EXITING.load(Ordering::Acquire) && unsafe { (*self.0.as_ptr()).od_chat_active != 0 }
    }
    pub(crate) fn end(&self) {
        if self.active() {
            // SAFETY: V6 explicitly supports clearing this flag from owner
            // callbacks. No reference into the control record crosses a call.
            unsafe { (*self.0.as_ptr()).od_chat_active = 0 }
        }
    }
}
