use crate::{Door, Encoding, Error, Result};
use std::time::Duration;

#[derive(Debug, Clone, Copy, Eq, PartialEq)]
#[non_exhaustive]
pub enum Connection {
    Local,
    Connected,
    Disconnected,
}

#[derive(Debug, Clone, Copy, Eq, PartialEq)]
#[non_exhaustive]
pub enum Key {
    Char(char),
    Up,
    Down,
    Left,
    Right,
    Home,
    End,
    PageUp,
    PageDown,
    Insert,
    Delete,
    ShiftTab,
    /// Function key numbered 1 to 12.
    Function(u8),
    /// An extended key without a portable name.
    Extended(u8),
}

#[derive(Debug, Clone, Copy, Eq, PartialEq)]
#[non_exhaustive]
pub enum InputSource {
    Local,
    Remote,
}

#[derive(Debug, Clone, Copy, Eq, PartialEq)]
#[non_exhaustive]
pub struct InputEvent {
    pub source: InputSource,
    pub key: Key,
}

impl Door {
    /// Native carrier detection can end a session before a disconnected
    /// state can be queried. A generic shutdown yields [Error::SessionEnded].
    pub fn connection(&mut self) -> Result<Connection> {
        self.session.connection()
    }
    /// Yield and service OpenDoors at intervals of at most 50 requested ms.
    pub fn sleep(&mut self, duration: Duration) -> Result<()> {
        self.session.sleep(duration)
    }
    pub fn reset_inactivity(&mut self) -> Result<()> {
        self.session.reset_inactivity()
    }
    /// Check for queued input. A pending byte can begin an incomplete character.
    pub fn key_pending(&mut self) -> Result<bool> {
        self.session.pending()
    }
    /// Discard native type-ahead and any incomplete Rust character.
    pub fn clear_input(&mut self) -> Result<()> {
        self.session.clear_input()
    }
    /// Wait for one decoded key and its source. V6 uses terminal translation
    /// while preserving ordinary control keys. A remote NUL prefixes a scan code.
    pub fn read_event(&mut self) -> Result<InputEvent> {
        self.session.read(None)?.ok_or(Error::SessionEnded)
    }
    pub fn read_key(&mut self) -> Result<Key> {
        Ok(self.read_event()?.key)
    }
    /// Wait for an event with one deadline across all bytes. A fractional
    /// millisecond rounds up. Zero selects [Self::poll_event]. An unfinished
    /// UTF-8 character survives a timeout. V6 reserves u32::MAX milliseconds.
    pub fn read_event_timeout(&mut self, timeout: Duration) -> Result<Option<InputEvent>> {
        self.session.read(Some(timeout))
    }
    /// Check the queue without an initial wait. V6 can still spend up to
    /// 250 ms between bytes translating an escape sequence. Use a small
    /// positive [Self::read_event_timeout] for a bounded frame.
    pub fn poll_event(&mut self) -> Result<Option<InputEvent>> {
        self.read_event_timeout(Duration::ZERO)
    }
    /// Read and echo up to 65534 encoded bytes, with backspace editing.
    /// Capacity excludes the reserved terminator. Ignore extra characters
    /// until Enter. UTF-8 length is measured on the wire, echo uses the
    /// configured CP437 display policy. CR, LF and CRLF each end one line.
    /// CR returns immediately. The next decoded read skips a paired LF from
    /// the same source. Raw reads still see every byte.
    pub fn read_line(&mut self, capacity: usize) -> Result<String> {
        if !(1..=65534).contains(&capacity) {
            return Err(Error::InvalidParameter("line capacity"));
        }
        let encoding = self.terminal()?.encoding;
        let width = |c: char| {
            if encoding == Encoding::Utf8 {
                c.len_utf8()
            } else {
                1
            }
        };
        let mut bytes = 0;
        let mut line = String::with_capacity(capacity + 1);
        loop {
            let event = self.read_event()?;
            match event.key {
                Key::Char(end @ ('\r' | '\n')) => {
                    if end == '\r' {
                        self.session.line_ended_at_cr(event.source);
                    }
                    self.println("")?;
                    return Ok(line);
                }
                Key::Char('\x08' | '\x7f') | Key::Delete => {
                    if let Some(last) = line.pop() {
                        bytes -= width(last);
                        self.print("\x08 \x08")?;
                    }
                }
                Key::Char(c) if !c.is_control() && bytes + width(c) <= capacity => {
                    self.print(c)?;
                    bytes += width(c);
                    line.push(c);
                }
                _ => {}
            }
        }
    }
    /// Wait for one of the supplied printable ASCII choices without echo.
    /// Matching ignores ASCII case and returns the spelling in choices.
    pub fn answer(&mut self, choices: &str) -> Result<char> {
        if choices.is_empty() || !choices.bytes().all(|b| b.is_ascii_graphic() || b == b' ') {
            return Err(Error::InvalidParameter("choices"));
        }
        loop {
            if let Key::Char(key) = self.read_key()? {
                if let Some(found) = choices.chars().find(|c| c.eq_ignore_ascii_case(&key)) {
                    return Ok(found);
                }
            }
        }
    }
}
