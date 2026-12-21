use super::{failure, input::Wait, sys, text, Session};
use crate::{builder::combine, Error, Result};
use std::{ffi::CString, path::Path, time::Duration};

struct Request<'a> {
    session: &'a mut Session,
    active: bool,
}

impl Request<'_> {
    fn acquire(&mut self, wait: Wait) -> Result<()> {
        // SAFETY: This request holds the exclusive session borrow and is
        // the only outstanding ticket. The deadline was checked by wait().
        let (status, code) = self.session.call(|ptr| unsafe {
            (*ptr).od_error = 0;
            let status = match wait {
                Wait::Immediate => sys::od_reserve_wait(0),
                Wait::Until(s, ms) => sys::od_reserve_wait_until(s, ms),
                Wait::Forever => sys::od_reserve_wait(sys::OD_NO_TIMEOUT),
            };
            (status, (*ptr).od_error)
        })?;
        match status {
            sys::OD_RESERVE_ACQUIRED => Ok(()),
            sys::OD_RESERVE_PENDING => Err(Error::Timeout),
            _ => {
                // A synchronization error detaches the native registry.
                self.active = false;
                Err(failure("wait for reservation", code))
            }
        }
    }
    fn release(&mut self) -> Result<()> {
        if !std::mem::take(&mut self.active) {
            return Ok(());
        }
        // SAFETY: The unique request is released or cancelled at most once.
        self.session
            .boolean("release reservation", || unsafe { sys::od_reserve_end() })
    }
}
impl Drop for Request<'_> {
    fn drop(&mut self) {
        let _ = self.release();
    }
}

impl Session {
    pub(crate) fn reserve<T>(
        &mut self,
        name: &str,
        timeout: Duration,
        work: impl FnOnce() -> Result<T>,
    ) -> Result<T> {
        if !(1..=31).contains(&name.len()) || !name.bytes().all(|b| (32..=126).contains(&b)) {
            return Err(Error::InvalidParameter("reservation name"));
        }
        let name = CString::new(name).map_err(|_| Error::InvalidParameter("reservation name"))?;
        let wait = self.wait(Some(timeout))?;
        // SAFETY: A validated terminated name is copied by the native registry.
        self.boolean("request reservation", || unsafe {
            sys::od_reserve_request(name.as_ptr())
        })?;
        let mut request = Request {
            session: self,
            active: true,
        };
        let result = request.acquire(wait).and_then(|_| work());
        combine(result, request.release())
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
    pub(crate) fn menu(&mut self, path: &Path, choices: &str) -> Result<Option<char>> {
        self.decoder.require_idle()?;
        if choices.is_empty() || !choices.bytes().all(|b| b.is_ascii_graphic() || b == b' ') {
            return Err(Error::InvalidParameter("menu choices"));
        }
        let mut path = text::path_bytes(path)?.to_vec();
        path.push(0);
        let mut keys = choices.as_bytes().to_vec();
        keys.push(0);
        // SAFETY: Both writable strings remain alive until the hotkey
        // pointer is cleared by od_hotkey_menu on return, including errors.
        let (key, code) = self.call(|p| unsafe {
            (*p).od_error = 0;
            let key = sys::od_hotkey_menu(path.as_mut_ptr().cast(), keys.as_mut_ptr().cast(), 1);
            (key, (*p).od_error)
        })?;
        if key != 0 {
            self.decoder.after_cr = [false; 2];
            Ok(Some(key as u8 as char))
        } else if code as u32 == sys::ERR_FILEOPEN {
            Ok(None)
        } else {
            Err(failure("hotkey menu", code))
        }
    }
    pub(crate) fn page(&mut self) -> Result<()> {
        self.decoder.require_idle()?;
        self.decoder.after_cr = [false; 2];
        // SAFETY: Native paging owns the prompt and all temporary storage.
        self.call(|_| unsafe { sys::od_page() })
    }
}
