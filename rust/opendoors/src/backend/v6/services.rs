use super::{failure, input::Wait, sys, text, Session};
use crate::{Error, MenuResult, MenuWait, ReservationStatus, Result};
use std::{ffi::CString, path::Path};

impl Session {
    pub(crate) fn wait_reservation(&mut self, wait: Wait) -> Result<ReservationStatus> {
        // SAFETY: The guard borrows the sole door throughout this wait.
        let (status, code) = self.call(|ptr| unsafe {
            (*ptr).od_error = 0;
            let status = match wait {
                Wait::Relative(ms) => sys::od_reserve_wait(ms),
                Wait::Until(s, ms) => sys::od_reserve_wait_until(s, ms),
            };
            (status, (*ptr).od_error)
        })?;
        match status {
            sys::OD_RESERVE_ACQUIRED => Ok(ReservationStatus::Acquired),
            sys::OD_RESERVE_PENDING => Ok(ReservationStatus::Pending),
            _ => Err(failure("wait for reservation", code)),
        }
    }

    pub(crate) fn end_reservation(&mut self) -> Result<()> {
        // SAFETY: The unique guard releases or cancels this ticket once.
        self.boolean("release reservation", || unsafe { sys::od_reserve_end() })
    }

    pub(crate) fn request_reservation(&mut self, name: &str) -> Result<()> {
        if !(1..=31).contains(&name.len()) || !name.bytes().all(|b| (32..=126).contains(&b)) {
            return Err(Error::InvalidParameter("reservation name"));
        }
        let name = CString::new(name).map_err(|_| Error::InvalidParameter("reservation name"))?;
        // SAFETY: The native registry copies the validated name.
        self.boolean("request reservation", || unsafe {
            sys::od_reserve_request(name.as_ptr())
        })
    }

    pub(crate) fn logging_enabled(&mut self) -> Result<bool> {
        // SAFETY: Only copy the scalar while the session is active.
        self.call(|ptr| unsafe { (*ptr).od_logfile_disable == 0 })
    }

    pub(crate) fn set_logging_enabled(&mut self, enabled: bool) -> Result<()> {
        // SAFETY: Update the live policy without replacing stream state.
        self.call(|ptr| unsafe { (*ptr).od_logfile_disable = (!enabled).into() })
    }

    pub(crate) fn open_log(&mut self) -> Result<()> {
        // SAFETY: V6 owns the configured file name and stream.
        let result = self.boolean("open log", || unsafe { sys::od_log_open() });
        if let Err(Error::Native { code: 0, .. }) = result {
            // Unix shares errno with Rust. Windows GetLastError is unrelated.
            #[cfg(unix)]
            let cause = std::io::Error::last_os_error();
            #[cfg(windows)]
            let cause = std::io::Error::other("native log initialization failed");
            // SAFETY: Copy the bounded path for diagnostics. It can be a
            // non-Unicode Unix file name or V6's default.
            let path = self.call(|ptr| unsafe { (*ptr).od_logfile_name })?;
            let bytes: Vec<_> = path
                .into_iter()
                .take_while(|b| *b != 0)
                .map(|b| b as u8)
                .collect();
            return Err(Error::Io(std::io::Error::new(
                cause.kind(),
                format!(
                    "cannot open log {}: {cause}",
                    String::from_utf8_lossy(&bytes)
                ),
            )));
        }
        result?;
        self.logging = true;
        Ok(())
    }

    pub(crate) fn log(&mut self, message: &str) -> Result<()> {
        if !self.logging {
            return Err(Error::Unsupported("logging without a configured file"));
        }
        if message.chars().any(char::is_control) {
            return Err(Error::InvalidParameter("log message"));
        }
        let bytes = CString::new(text::encode(message, self.errors)?)
            .map_err(|_| Error::InvalidParameter("log message"))?;
        // SAFETY: A terminated, literal message lives through the synchronous flush.
        self.boolean("log", || unsafe { sys::od_log_write(bytes.as_ptr()) })
    }
    pub(crate) fn menu(
        &mut self,
        path: &Path,
        choices: &[u8],
        wait: MenuWait,
    ) -> Result<MenuResult> {
        self.decoder.require_idle()?;
        if choices.contains(&0) || (wait == MenuWait::Wait && choices.iter().all(|b| *b == b'\n')) {
            return Err(Error::InvalidParameter("menu choices"));
        }
        let mut path = text::path_bytes(path)?.to_vec();
        path.push(0);
        let mut keys = choices.to_vec();
        keys.push(0);
        // SAFETY: Both writable strings remain alive until the hotkey
        // pointer is cleared by od_hotkey_menu on return, including errors.
        let (key, code) = self.call(|p| unsafe {
            (*p).od_error = 0;
            let key = sys::od_hotkey_menu(
                path.as_mut_ptr().cast(),
                keys.as_mut_ptr().cast(),
                (wait == MenuWait::Wait).into(),
            );
            (key, (*p).od_error)
        })?;
        if key != 0 {
            self.decoder.after_cr = [false; 2];
            Ok(MenuResult::Selected(key as u8))
        } else if code as u32 == sys::ERR_FILEOPEN {
            Ok(MenuResult::Missing)
        } else if code == 0 && wait == MenuWait::DuringDisplay {
            Ok(MenuResult::Displayed)
        } else {
            Err(failure("hotkey menu", code))
        }
    }
    pub(crate) fn chat_active(&mut self) -> Result<bool> {
        // SAFETY: Copy one live flag without borrowing native memory.
        self.call(|ptr| unsafe { (*ptr).od_chat_active != 0 })
    }

    pub(crate) fn chat(&mut self) -> Result<()> {
        self.decoder.require_idle()?;
        self.decoder.after_cr = [false; 2];
        // SAFETY: V6 owns the chat loop, display and input buffers.
        match self.command("chat", || unsafe { sys::od_chat() }) {
            // Plain text chat is supported. Its optional color changes can
            // leave ERR_NOGRAPHICS even after successful chat cleanup.
            Err(Error::NoAnsi) => Ok(()),
            result => result,
        }
    }

    pub(crate) fn can_page(&mut self) -> Result<bool> {
        // SAFETY: Query the live policy on the owning thread.
        self.call(|_| unsafe { sys::od_can_page() != 0 })
    }

    pub(crate) fn page(&mut self) -> Result<()> {
        self.decoder.require_idle()?;
        self.decoder.after_cr = [false; 2];
        // SAFETY: Native paging owns the prompt and all temporary storage.
        self.call(|_| unsafe { sys::od_page() })
    }
}

pub(crate) struct FileTicket(std::ptr::NonNull<sys::tODFileLock>);

// SAFETY: No thread-local session state. Native file operations serialize
// access to the POSIX descriptor list. Ownership moves with the ticket.
unsafe impl Send for FileTicket {}

impl FileTicket {
    pub(crate) fn acquire_with(
        path: &Path,
        shared: bool,
        timeout: Option<std::time::Duration>,
        native: bool,
    ) -> Result<Self> {
        #[cfg(windows)]
        let mut name = {
            use std::os::windows::ffi::OsStrExt;
            path.as_os_str().encode_wide().collect::<Vec<_>>()
        };
        #[cfg(unix)]
        let mut name = {
            use std::os::unix::ffi::OsStrExt;
            path.as_os_str().as_bytes().to_vec()
        };
        if name.is_empty() || name.contains(&0) {
            return Err(Error::InvalidParameter("path"));
        }
        name.push(0);
        let ms = timeout
            .map(super::milliseconds)
            .transpose()?
            .unwrap_or(sys::OD_NO_TIMEOUT);
        let strategy = if native {
            sys::OD_LOCK_NATIVE
        } else {
            sys::OD_LOCK_PORTABLE
        };
        let mut ticket = std::ptr::null_mut();
        let mut reason = sys::tODLockError {
            operation: std::ptr::null(),
            code: 0,
        };
        // SAFETY: Name has native units and a terminator. Both output slots live through the call.
        let status = unsafe {
            sys::od_lock_file_ex(
                name.as_ptr().cast(),
                shared.into(),
                ms,
                strategy as _,
                &mut ticket,
                &mut reason,
            )
        };
        if status == sys::OD_RESERVE_PENDING {
            return Err(Error::Timeout);
        }
        if !reason.operation.is_null() {
            // SAFETY: Diagnostics point to static, terminated strings in the native library.
            let operation = unsafe { std::ffi::CStr::from_ptr(reason.operation) }
                .to_str()
                .unwrap_or("lock");
            return Err(Error::FileLock {
                operation,
                path: path.into(),
                source: std::io::Error::from_raw_os_error(reason.code as _),
            });
        }
        std::ptr::NonNull::new(ticket)
            .map(Self)
            .ok_or_else(|| failure("file lock", 0))
    }

    pub(crate) fn acquire(
        path: &Path,
        shared: bool,
        timeout: Option<std::time::Duration>,
    ) -> Result<Self> {
        let path =
            CString::new(text::path_bytes(path)?).map_err(|_| Error::InvalidParameter("path"))?;
        let ms = timeout
            .map(super::milliseconds)
            .transpose()?
            .unwrap_or(sys::OD_NO_TIMEOUT);
        let mut ticket = std::ptr::null_mut();
        // SAFETY: The name is terminated and the output slot is valid for
        // this call. No door or callback state is needed.
        let status = unsafe { sys::od_lock_file(path.as_ptr(), shared.into(), ms, &mut ticket) };
        if status == sys::OD_RESERVE_PENDING {
            return Err(Error::Timeout);
        }
        std::ptr::NonNull::new(ticket)
            .map(Self)
            .ok_or_else(|| failure("file lock", 0))
    }
    pub(crate) fn release(self) -> Result<()> {
        // SAFETY: This consumes the one reference returned by acquire.
        if unsafe { sys::od_unlock_file(self.0.as_ptr()) } == 0 {
            Err(failure("release file lock", 0))
        } else {
            Ok(())
        }
    }
}

pub(crate) struct Editor {
    pub(super) ptr: std::ptr::NonNull<sys::tODTerminal>,
    _claim: sys::PreinitGuard,
}

// SAFETY: No thread-local terminal state is used. The exclusive claim travels
// with the owner and mutable access serializes all input and restoration.
unsafe impl Send for Editor {}

impl Editor {
    pub(crate) fn open() -> Result<Self> {
        let claim = sys::try_preinit_guard().ok_or(Error::AlreadyInitialized)?;
        // SAFETY: The pre-session claim excludes all other terminal and session owners.
        let ptr = std::ptr::NonNull::new(unsafe { sys::od_terminal_open() })
            .ok_or(Error::Unsupported("local console"))?;
        Ok(Self { ptr, _claim: claim })
    }
    pub(crate) fn size(&self) -> Result<(u16, u16)> {
        let (mut w, mut h) = (0, 0);
        // SAFETY: Both outputs are writable and the claim owns a live terminal.
        if unsafe { sys::od_terminal_size(self.ptr.as_ptr(), &mut w, &mut h) } == 0 {
            return Err(failure("terminal size", 0));
        }
        Ok((w, h))
    }
    pub(crate) fn poll(&mut self) -> Result<Option<crate::Key>> {
        let (mut code, mut scan) = (0, 0);
        // SAFETY: The editor is borrowed exclusively and both outputs are valid.
        match unsafe { sys::od_terminal_poll(self.ptr.as_ptr(), &mut code, &mut scan) } {
            0 => Ok(None),
            1 if scan != 0 => Ok(Some(super::input::extended(code as u8))),
            1 => Ok(Some(crate::Key::Char(
                char::from_u32(code).ok_or(Error::Encoding)?,
            ))),
            _ => Err(failure("terminal input", 0)),
        }
    }
    pub(crate) fn close(self) -> Result<()> {
        // SAFETY: Consume the unique acquisition before releasing its claim.
        if unsafe { sys::od_terminal_close(self.ptr.as_ptr()) } == 0 {
            return Err(failure("restore terminal", 0));
        }
        Ok(())
    }
}
