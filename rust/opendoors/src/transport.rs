use crate::{builder::combine, Door, DoorBuilder, Error, Result};
use std::time::Duration;

/// Directions in which a Telnet connection uses BINARY, relative to the door.
/// IAC escaping still applies in both directions.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum TelnetBinary {
    /// Neither direction uses BINARY.
    None,
    /// Receive binary data from the peer.
    Receive,
    /// Transmit binary data to the peer.
    Transmit,
    /// Use BINARY for sending and receiving.
    Both,
}

/// Current transport settings. An RFC 859 response may change both directions.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
#[non_exhaustive]
pub struct TelnetStatus {
    /// Effective BINARY directions, including any fallback before a report.
    pub mode: TelnetBinary,
    /// True once the peer has supplied a valid STATUS snapshot.
    pub reported: bool,
}

impl DoorBuilder {
    /// Specify the existing Telnet BINARY directions until STATUS is known.
    /// This overrides OPENDOORS_TELNET_BINARY and does not negotiate BINARY.
    pub fn telnet_binary_fallback(mut self, mode: TelnetBinary) -> Self {
        self.telnet_binary = Some(mode);
        self
    }
}

impl Door {
    /// Sample the effective directions without waiting. Returns None for
    /// local sessions and transports other than Telnet.
    pub fn telnet_binary(&mut self) -> Result<Option<TelnetStatus>> {
        self.session.telnet_binary()
    }

    /// Read remote data after transport framing, before key or text decoding.
    /// Wait for the first byte, then drain immediately available data up to
    /// the buffer length. An empty buffer returns zero. A timeout before the
    /// first byte returns [Error::Timeout]. After partial progress the count
    /// takes precedence and the caller should read again.
    ///
    /// Bytes retained from an incomplete UTF-8 character are returned first.
    /// A replayed event or pending operator key yields [Error::Unsupported]
    /// before any bytes have been read. Consume it with [Self::read_event].
    pub fn read_raw(&mut self, bytes: &mut [u8], timeout: Option<Duration>) -> Result<usize> {
        self.session.read_raw(bytes, timeout)
    }

    /// Wait for one remote data byte, including NUL. A timeout yields None.
    pub fn read_byte_timeout(&mut self, timeout: Duration) -> Result<Option<u8>> {
        let mut byte = [0];
        match self.read_raw(&mut byte, Some(timeout)) {
            Ok(_) => Ok(Some(byte[0])),
            Err(Error::Timeout) => Ok(None),
            Err(error) => Err(error),
        }
    }

    /// Set kernel output policy and return its previous value. Enabling
    /// output can run deferred work immediately. Prefer the scoped
    /// [Self::with_unsolicited_output_disabled] for temporary suppression.
    pub fn set_unsolicited_output(&mut self, enabled: bool) -> Result<bool> {
        self.session.unsolicited_output(enabled)
    }

    /// Defer kernel warnings and operator chat and shell requests while
    /// running a protocol exchange. Explicit writes and callbacks still run.
    /// Carrier loss, inactivity limits and session termination still apply.
    ///
    /// Include retries and protocol cleanup in the closure. Restoring the
    /// previous setting can run the kernel and end the session. Nested calls
    /// preserve the outer setting. If the session ended during work, there
    /// is nothing to restore. Unwinding restores it on a best-effort basis.
    pub fn with_unsolicited_output_disabled<T>(
        &mut self,
        work: impl FnOnce(&mut Door) -> Result<T>,
    ) -> Result<T> {
        let previous = self.session.unsolicited_output(false)?;
        let mut guard = Restore {
            door: self,
            previous: Some(previous),
        };
        let result = work(guard.door);
        combine(result, guard.restore())
    }
}

struct Restore<'a> {
    door: &'a mut Door,
    previous: Option<bool>,
}

impl Restore<'_> {
    fn restore(&mut self) -> Result<()> {
        if let Some(previous) = self.previous.take() {
            self.door.session.restore_unsolicited_output(previous)?;
        }
        Ok(())
    }
}

impl Drop for Restore<'_> {
    fn drop(&mut self) {
        let _ = self.restore();
    }
}

/// An owned protocol exchange for callers that cannot use a Rust closure.
/// Call [Self::restore] to resume the session. Dropping the scope without
/// restoring it attempts restoration and then closes the door.
#[must_use]
pub struct SuppressedDoor {
    door: Option<Door>,
    previous: bool,
}

impl Door {
    /// Temporarily defer unsolicited output across multiple calls.
    /// On failure the caller retains ownership of the door.
    /// Prefer [Self::with_unsolicited_output_disabled] for scoped Rust code.
    #[allow(
        clippy::result_large_err,
        reason = "The public API returns the live Door by value on failure"
    )]
    pub fn suppress_unsolicited_output(
        mut self,
    ) -> std::result::Result<SuppressedDoor, (Door, Error)> {
        match self.session.unsolicited_output(false) {
            Ok(previous) => Ok(SuppressedDoor {
                door: Some(self),
                previous,
            }),
            Err(error) => Err((self, error)),
        }
    }
}

impl SuppressedDoor {
    /// Borrow the door during this exchange.
    pub fn door(&mut self) -> &mut Door {
        self.door.as_mut().expect("active suppression scope")
    }

    /// Restore the previous setting and return the owner even if the
    /// cooperative kernel initiated shutdown while resuming output.
    pub fn restore(mut self) -> (Door, Result<()>) {
        let mut door = self.door.take().expect("active suppression scope");
        let result = door.session.restore_unsolicited_output(self.previous);
        (door, result)
    }
}

impl Drop for SuppressedDoor {
    fn drop(&mut self) {
        if let Some(door) = &mut self.door {
            let _ = door.session.restore_unsolicited_output(self.previous);
        }
    }
}
