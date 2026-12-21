mod caller;
mod input;
mod notifications;
mod output;
mod screen;
mod services;
mod text;

use crate::{DoorBuilder, Encoding, EncodingErrors, Error, Result, TelnetBinary, TelnetStatus};
use opendoors_sys as sys;
pub(crate) use screen::Snapshot;
use std::ptr::NonNull;
use std::sync::atomic::{AtomicBool, Ordering};
pub(crate) use text::{character, encode};

// V6 can initiate shutdown from inside any cooperative call. The hook is
// process-lifetime, cannot unwind and never reaches back into a Rust borrow.
static EXITING: AtomicBool = AtomicBool::new(false);

unsafe extern "C" fn before_exit() {
    EXITING.store(true, Ordering::Release);
    notifications::ending();
}

pub(crate) struct Session {
    // NonNull keeps the unique owner !Send + !Sync. No Rust reference to
    // foreign storage may live across an API call, including a blocking one.
    control: NonNull<sys::tODControl>,
    errors: EncodingErrors,
    decoder: input::Decoder,
    logging: bool,
    lost: bool,
}

impl Session {
    pub(crate) fn start(config: DoorBuilder) -> Result<Self> {
        let setup = caller::Setup::prepare(&config)?;
        if !sys::try_claim_session() {
            return Err(Error::AlreadyInitialized);
        }
        // SAFETY: We hold the sole initialization claim. The control object
        // belongs to the library for its entire loaded lifetime. Access packed
        // fields by value and retain only a static callback.
        unsafe {
            let control = NonNull::new(sys::od_control_get()).ok_or(Error::SessionEnded)?;
            let ptr = control.as_ptr();
            // Some fatal V6 paths bypass od_exit and call exit directly.
            // Never let an initialization failure look like process success.
            (*ptr).od_errorlevel[sys::ERRORLEVEL_CRITICAL as usize] = 1;
            (*ptr).od_prog_name = setup.name;
            (*ptr).od_prog_version = setup.version;
            (*ptr).info_path = setup.path;
            (*ptr).od_maxtime = setup.maximum;
            if let Some(node) = config.node {
                (*ptr).od_node = node;
            }
            if let Some(encoding) = config.encoding {
                (*ptr).od_cp437_to_utf8_out = (encoding == Encoding::Utf8).into();
            }
            if let Some(mode) = config.telnet_binary {
                let rx = matches!(mode, TelnetBinary::Receive | TelnetBinary::Both);
                let tx = matches!(mode, TelnetBinary::Transmit | TelnetBinary::Both);
                if sys::od_set_telnet_binary_fallback(rx.into(), tx.into()) == 0 {
                    return Err(Error::Initialization);
                }
            }
            (*ptr).od_noexit = 1;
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
            if config.notifications {
                notifications::enable();
                (*ptr).od_cbefore_chat = Some(notifications::start);
                (*ptr).od_cafter_chat = Some(notifications::end);
                (*ptr).od_time_msg_func = Some(notifications::time);
            }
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
            sys::od_init();
            if EXITING.load(Ordering::Acquire) {
                return Err(Error::SessionEnded);
            }
            // Returning V6 synchronization and presentation startup failures
            // set ERR_GENERALFAILURE. Other diagnostics may be nonfatal.
            if (*ptr).od_error == sys::ERR_GENERALFAILURE as sys::INT16 {
                return Err(Error::Initialization);
            }
            let mut session = Self {
                control,
                errors: config.encoding_errors,
                decoder: input::Decoder::default(),
                logging: setup.log.is_some(),
                lost: false,
            };
            if let Some(policy) = setup.inactivity {
                session.apply_inactivity(policy)?;
            }
            if let Some(path) = &config.log_file {
                let result = session.boolean("open log", || sys::od_log_open());
                if let Err(Error::Native { code: 0, .. }) = result {
                    // V6 leaves file errors in the C runtime. Unix shares
                    // errno with Rust. Windows GetLastError is unrelated.
                    #[cfg(unix)]
                    let cause = std::io::Error::last_os_error();
                    #[cfg(windows)]
                    let cause = std::io::Error::other("native log initialization failed");
                    return Err(Error::Io(std::io::Error::new(
                        cause.kind(),
                        format!("cannot open log {}: {cause}", path.display()),
                    )));
                }
                result?;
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

    pub(crate) fn poll(&mut self) -> Result<()> {
        // SAFETY: call enforces exclusive access to an active session.
        self.call(|_| unsafe { sys::od_kernel() })
    }

    pub(crate) fn close(&mut self, hangup: bool) -> Result<()> {
        if EXITING.swap(true, Ordering::AcqRel) {
            return Ok(());
        }
        // SAFETY: This is the sole transition to closing. The stored pointer
        // remains valid for direct reads after native shutdown. Clear stale
        // diagnostics so only errors reported during cleanup are surfaced.
        let code = unsafe {
            (*self.control.as_ptr()).od_error = 0;
            sys::od_exit(0, hangup.into());
            (*self.control.as_ptr()).od_error
        };
        if code == 0 {
            Ok(())
        } else {
            Err(Error::Native {
                operation: "shutdown",
                code: code.into(),
            })
        }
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
