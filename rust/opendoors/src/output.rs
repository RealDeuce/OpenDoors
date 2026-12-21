use crate::{Door, Error, Result};
use std::{fmt, path::Path, time::Duration};

/// Which displays receive output. Each operation lists supported destinations.
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
pub enum Destination {
    Local,
    Remote,
    Both,
}

/// Progress in original input bytes, even when Telnet expands a byte on the wire.
pub struct SendError<'a> {
    pub accepted: usize,
    pub unsent: &'a [u8],
    pub error: Error,
}

impl fmt::Display for SendError<'_> {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(
            f,
            "{} after {} bytes ({} remaining)",
            self.error,
            self.accepted,
            self.unsent.len()
        )
    }
}

impl fmt::Debug for SendError<'_> {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        fmt::Display::fmt(self, f)
    }
}
impl std::error::Error for SendError<'_> {
    fn source(&self) -> Option<&(dyn std::error::Error + 'static)> {
        Some(&self.error)
    }
}

impl Door {
    /// Format first, then display literal text on both screens. Percent signs
    /// and backticks are ordinary characters. Control characters are retained.
    /// V6 uses CP437 cells, including with UTF-8 transport. By default a
    /// character outside CP437 rejects the entire write.
    pub fn print(&mut self, text: impl fmt::Display) -> Result<()> {
        self.session.print(&text.to_string())
    }
    /// As [Self::print], followed by CR LF in the same block.
    pub fn println(&mut self, text: impl fmt::Display) -> Result<()> {
        self.session.print(&format!("{text}\r\n"))
    }
    /// Counted CP437 display, including NUL. Supports Both or Remote.
    /// Native display operations cannot confirm delivery. For progress
    /// reporting, use [Self::write_raw].
    pub fn write_encoded(&mut self, bytes: &[u8], to: Destination) -> Result<()> {
        self.session.display(bytes, to)
    }
    /// Interpret an ANSI, AVATAR or BBS display stream. Supports Local or
    /// Both. Embedded NUL is rejected. Local-only changes do not affect a
    /// remote session's virtual screen. Commands can pause for input.
    pub fn write_emulated(&mut self, bytes: &[u8], to: Destination) -> Result<()> {
        self.session.emulate(bytes, to)
    }
    /// Send bytes directly to Remote, with one retry budget for the block.
    /// None allows indefinite retries. Zero makes an immediate attempt.
    /// On timeout resume with exactly [SendError::unsent]. Keep CR LF together
    /// in Telnet NVT mode. Telnet always doubles IAC. Success means acceptance
    /// by the transport. It does not confirm delivery.
    pub fn write_raw<'a>(
        &mut self,
        bytes: &'a [u8],
        to: Destination,
        timeout: Option<Duration>,
    ) -> std::result::Result<(), SendError<'a>> {
        self.session.send(bytes, to, timeout)
    }
    /// Display a trusted BBS file. Omit the extension for native selection
    /// according to the caller's RIP, AVATAR, ANSI or plain text capabilities.
    pub fn send_file(&mut self, path: impl AsRef<Path>) -> Result<()> {
        self.session.send_file(path.as_ref())
    }
}
