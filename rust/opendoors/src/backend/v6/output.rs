use super::{failure, milliseconds, sys, text, Session};
use crate::{Destination, Error, Result, SendError};
use std::{ffi::CString, path::Path, time::Duration};

fn count(bytes: &[u8]) -> Result<i32> {
    bytes
        .len()
        .try_into()
        .map_err(|_| Error::InvalidParameter("output length"))
}

impl Session {
    pub(crate) fn print(&mut self, value: &str) -> Result<()> {
        self.display(&text::encode(value, self.errors)?, Destination::Both)
    }
    pub(crate) fn display(&mut self, bytes: &[u8], to: Destination) -> Result<()> {
        let echo = match to {
            Destination::Both => 1,
            Destination::Remote if self.local()? => {
                return Err(Error::Unsupported("no remote connection"))
            }
            Destination::Remote => 0,
            Destination::Local => return Err(Error::Unsupported("local-only counted display")),
        };
        let size = count(bytes)?;
        // SAFETY: The buffer remains readable for exactly size bytes through the call.
        self.call(|_| unsafe { sys::od_disp(bytes.as_ptr().cast(), size, echo) })
    }
    pub(crate) fn emulate(&mut self, bytes: &[u8], to: Destination) -> Result<()> {
        let echo = match to {
            Destination::Both => 1,
            Destination::Local => 0,
            Destination::Remote => return Err(Error::Unsupported("remote-only emulation")),
        };
        count(bytes)?;
        let stream =
            CString::new(bytes).map_err(|_| Error::InvalidParameter("emulation stream"))?;
        // SAFETY: Native processing stops at the owned terminator and retains no pointer.
        self.call(|_| unsafe { sys::od_disp_emu(stream.as_ptr(), echo) })
    }
    pub(crate) fn send_file(&mut self, path: &Path) -> Result<()> {
        let path =
            CString::new(text::path_bytes(path)?).map_err(|_| Error::InvalidParameter("path"))?;
        // SAFETY: The terminated filename outlives synchronous selection and display.
        self.boolean("display file", || unsafe {
            sys::od_send_file(path.as_ptr())
        })
    }
    pub(crate) fn send<'a>(
        &mut self,
        bytes: &'a [u8],
        to: Destination,
        timeout: Option<Duration>,
    ) -> std::result::Result<(), SendError<'a>> {
        let mut sent = 0;
        let result = (|| {
            if to != Destination::Remote {
                return Err(Error::Unsupported("raw display echo"));
            }
            if self.local()? {
                return Err(Error::Unsupported("no remote connection"));
            }
            let size = count(bytes)?;
            let budget = timeout
                .map(milliseconds)
                .transpose()?
                .unwrap_or(sys::OD_NO_TIMEOUT);
            // SAFETY: The payload and exclusive output slot live through this one
            // synchronous call. Read progress even if shutdown interrupts the send.
            let (status, code) = self.call(|ptr| unsafe {
                (*ptr).od_error = 0;
                let status = sys::od_send(bytes.as_ptr().cast(), size, &mut sent, budget);
                (status, (*ptr).od_error)
            })?;
            match status {
                sys::OD_SEND_OK if sent == size => Ok(()),
                sys::OD_SEND_TIMEOUT => Err(Error::Timeout),
                _ => Err(failure("send", code)),
            }
        })();
        result.map_err(|error| {
            let accepted = usize::try_from(sent).unwrap_or(0).min(bytes.len());
            SendError {
                accepted,
                unsent: &bytes[accepted..],
                error,
            }
        })
    }
}
