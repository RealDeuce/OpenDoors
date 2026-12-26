use crate::{Door, Encoding, Error, Result};
use std::time::Duration;

/// Connection state observed when the door checks for a caller.
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
#[non_exhaustive]
pub enum Connection {
    /// The session uses local input and output.
    Local,
    /// A remote caller is present.
    Connected,
    /// The remote carrier has been lost.
    Disconnected,
}

/// A decoded character or a translated keyboard command.
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
#[non_exhaustive]
pub enum Key {
    /// One decoded character, including ordinary control characters.
    Char(char),
    /// Up arrow.
    Up,
    /// Down arrow.
    Down,
    /// Left arrow.
    Left,
    /// Right arrow.
    Right,
    /// Home key.
    Home,
    /// End key.
    End,
    /// Page Up key.
    PageUp,
    /// Page Down key.
    PageDown,
    /// Insert key.
    Insert,
    /// Delete key.
    Delete,
    /// Reverse tab from Shift+Tab.
    ShiftTab,
    /// Function key numbered 1 to 12.
    Function(u8),
    /// An extended key without a portable name.
    Extended(u8),
}

/// Origin of an input event.
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
#[non_exhaustive]
pub enum InputSource {
    /// Operator keyboard or local console.
    Local,
    /// Input received from the caller.
    Remote,
}

/// A decoded keystroke together with its origin.
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
#[non_exhaustive]
pub struct InputEvent {
    /// Where the key was entered.
    pub source: InputSource,
    /// Decoded character or keyboard command.
    pub key: Key,
}

/// A translated event and its time on the session clock.
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
pub struct TimedInput {
    /// The decoded input.
    pub event: InputEvent,
    /// Time at which the last byte entered the OpenDoors queue.
    pub arrival: Duration,
}

/// Character encoding and key translation for a single byte event.
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
pub enum InputMode {
    /// Translate terminal sequences and control shortcuts such as Ctrl-E.
    Normal,
    /// Translate terminal sequences but preserve control bytes.
    RawControl,
    /// Preserve individual remote bytes, including NUL and Escape.
    Raw,
    /// Translate keys and return only characters representable in CP437.
    Cp437,
    /// Like Cp437, but preserve control bytes such as Ctrl-E.
    Cp437RawControl,
}

/// Choose how long to wait for [Door::read_byte_event].
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
pub enum InputWait {
    /// Check the queue immediately.
    Poll,
    /// Wait indefinitely for input.
    Forever,
    /// Bound the initial wait. Sequence translation can take additional time.
    Timeout(Duration),
    /// Bound the whole operation using the clock from [Door::elapsed].
    Until(Duration),
}

/// A wire or CP437 byte, or a translated extended key.
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
pub enum ByteKey {
    /// One input byte, including zero in raw mode.
    Byte(u8),
    /// A named key or [Key::Extended]. Never contains [Key::Char].
    Extended(Key),
}

/// A wire byte, CP437 byte or translated extended key.
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
pub struct ByteEvent {
    /// Where the byte or key was entered.
    pub source: InputSource,
    /// Input after the requested key translation.
    pub key: ByteKey,
}

/// One page of a numbered selection, with packed PC attributes.
#[derive(Debug, Clone)]
#[non_exhaustive]
pub struct ChoicePage {
    /// Absolute zero-based start, divisible by the page size.
    pub first: u32,
    /// Record count across all pages.
    pub total: u32,
    /// Maximum labels per page, one through nine.
    pub size: u16,
    /// Number and label color.
    pub label_attribute: u8,
    /// Navigation color.
    pub prompt_attribute: u8,
    /// Previous page legend, including any separator.
    pub previous: String,
    /// Next page legend, including any separator.
    pub next: String,
    /// Cancellation legend.
    pub quit: String,
}

impl ChoicePage {
    /// Start at record zero with standard navigation legends.
    pub fn new(total: u32, size: u16) -> Self {
        Self {
            first: 0,
            total,
            size,
            label_attribute: 7,
            prompt_attribute: 7,
            previous: "[P]rev ".into(),
            next: "[N]ext ".into(),
            quit: "[Q]uit".into(),
        }
    }
}

/// Editing and display policy for an individual prompt. The default is silent.
#[derive(Debug, Default, Clone, Copy, Eq, PartialEq)]
#[non_exhaustive]
pub struct ReadOptions {
    /// Echo accepted characters.
    pub echo: bool,
    /// Send CRLF after the completed response.
    pub newline: bool,
    /// Disable Backspace editing. Remote DEL is always skipped as extended Delete.
    pub no_edit: bool,
    /// Discard excess and unrepresentable line input. Integers remain strict.
    pub discard: bool,
    /// Accept controls except NUL in [Door::read_char]. Remote DEL is extended Delete and is skipped.
    pub controls: bool,
    /// Skip characters outside CP437 before echo in [Door::read_char] only.
    pub cp437_only: bool,
    /// Printable CP437 echo mask. Zero echoes the input itself.
    pub mask: u8,
    /// Character code which cancels the response. Zero disables cancellation.
    pub cancel: u32,
    /// Absolute deadline in [Door::elapsed] time.
    pub deadline: Option<Duration>,
    pub(crate) after_cr: [bool; 2],
}

impl Door {
    /// Wait for any key (extended keys return NUL) or just Enter.
    /// An empty message selects the built-in prompt. Only the deadline applies.
    pub fn pause(&mut self, message: &str, enter_only: bool, options: ReadOptions) -> Result<char> {
        self.pause_with(message, enter_only, options, true, None)
    }

    /// Like [Self::pause], with optional CRLF and a temporary prompt attribute.
    pub fn pause_with(
        &mut self,
        message: &str,
        enter_only: bool,
        options: ReadOptions,
        newline: bool,
        attribute: Option<u8>,
    ) -> Result<char> {
        self.session
            .pause(message, enter_only, options, newline, attribute)
    }

    /// Show just the supplied page. Returns (absolute index, selected).
    /// When selected is false, fetch the page starting at that index.
    /// Q or Escape returns None.
    pub fn select_page(
        &mut self,
        items: &[&str],
        page: &ChoicePage,
        options: ReadOptions,
    ) -> Result<Option<(u32, bool)>> {
        self.session.select_page(items, page, options)
    }

    /// Choose from numbered pages of one to nine labels. Return the original
    /// zero-based index or None on Q or Escape. Only the deadline applies.
    pub fn select(
        &mut self,
        items: &[&str],
        page_size: usize,
        options: ReadOptions,
    ) -> Result<Option<usize>> {
        self.session.select(items, page_size, options)
    }

    /// Read a bounded decimal integer. Empty input selects the optional
    /// default. Supply an invalid-input message to retry under the same
    /// deadline, or None to return [Error::InvalidInput].
    pub fn read_int(
        &mut self,
        range: std::ops::RangeInclusive<i32>,
        default: Option<i32>,
        invalid: Option<&str>,
        options: ReadOptions,
    ) -> Result<Option<i32>> {
        self.session
            .read_int(range, default, invalid, options, None)
    }
    /// Use a temporary PC attribute for numeric retry messages.
    pub fn read_int_styled(
        &mut self,
        range: std::ops::RangeInclusive<i32>,
        default: Option<i32>,
        invalid: Option<&str>,
        attribute: u8,
        options: ReadOptions,
    ) -> Result<Option<i32>> {
        self.session
            .read_int(range, default, invalid, options, Some(attribute))
    }

    /// Read up to capacity UTF-8 bytes. Cancellation yields None, expiration
    /// yields [Error::Timeout] and an overlong line yields [Error::InvalidInput].
    pub fn read_line_with(
        &mut self,
        capacity: usize,
        options: ReadOptions,
    ) -> Result<Option<String>> {
        self.session
            .read_prompt(capacity, None, true, None, options)?
            .map(|bytes| String::from_utf8(bytes).map_err(|_| Error::Encoding))
            .transpose()
    }

    /// Read up to capacity CP437 bytes. Reject an unmappable response by default.
    pub fn read_cp437(&mut self, capacity: usize, options: ReadOptions) -> Result<Option<Vec<u8>>> {
        self.session
            .read_prompt(capacity, None, false, None, options)
    }

    /// Skip extended keys. Return a printable character or CR, or None on cancellation.
    pub fn read_char(&mut self, options: ReadOptions) -> Result<Option<char>> {
        self.session
            .read_prompt(4, Some(""), true, None, options)?
            .map(|bytes| {
                std::str::from_utf8(&bytes)
                    .ok()
                    .and_then(|s| s.chars().next())
                    .ok_or(Error::Encoding)
            })
            .transpose()
    }

    /// Match printable ASCII choices case-insensitively, optionally accepting Enter.
    pub fn answer_with(
        &mut self,
        choices: &str,
        default: Option<char>,
        options: ReadOptions,
    ) -> Result<Option<char>> {
        if choices.is_empty() {
            return Err(Error::InvalidParameter("choices"));
        }
        Ok(self
            .session
            .read_prompt(1, Some(choices), false, default, options)?
            .map(|bytes| char::from(bytes[0])))
    }

    /// Report carrier loss to the next Unix stdio carrier check. A signal
    /// listener can call this from another thread without borrowing the door.
    #[cfg(unix)]
    pub fn notify_hangup() {
        crate::backend::notify_hangup();
    }

    /// Elapsed time since initialization in milliseconds.
    /// Uses a monotonic clock on Unix and Windows.
    pub fn elapsed(&mut self) -> Result<Duration> {
        self.session.elapsed()
    }

    /// Read a decoded event by a deadline measured from session startup.
    /// Rounds up to milliseconds. An expired deadline consumes no input.
    pub fn read_event_until(&mut self, deadline: Duration) -> Result<Option<InputEvent>> {
        self.session.read_until(deadline)
    }

    /// Read one byte or extended key without folding CRLF. The CP437 modes
    /// skip malformed and unmapped input. Other modes return wire bytes,
    /// including a UTF-8 prefix retained across a timeout.
    pub fn read_byte_event(
        &mut self,
        mode: InputMode,
        wait: InputWait,
    ) -> Result<Option<ByteEvent>> {
        self.session.byte_event(mode, wait)
    }

    /// Wait for one untranslated byte from either keyboard, skipping LF.
    pub fn read_key_byte(&mut self) -> Result<u8> {
        self.session.key_byte(true)
    }

    /// Check for a non-LF byte. V6 reports both NUL and an empty queue
    /// as None. Use [Self::read_byte_event] to distinguish them.
    pub fn poll_key_byte(&mut self) -> Result<Option<u8>> {
        Ok(match self.session.key_byte(false)? {
            0 => None,
            byte => Some(byte),
        })
    }

    /// Legacy byte queue source. Initially Remote, even before any input.
    /// Event reads report their source directly and leave this flag unchanged.
    pub fn last_key_source(&mut self) -> Result<InputSource> {
        self.session.last_key_source()
    }

    /// Wait for a case-insensitive single-byte choice, preserving the
    /// spelling in choices. The native queue skips LF. Include at least
    /// one other choice and no NUL bytes.
    pub fn answer_byte(&mut self, choices: &[u8]) -> Result<u8> {
        self.session.answer_byte(choices)
    }

    /// Native carrier detection can end a session before a disconnected
    /// state can be queried. A generic shutdown yields [Error::SessionEnded].
    /// A disconnected socket can still have queued input. Read or poll input
    /// until automatic shutdown to drain it. Use the launch snapshot for
    /// the original local or remote classification.
    pub fn connection(&mut self) -> Result<Connection> {
        self.session.connection()
    }
    /// Yield and service OpenDoors at intervals of at most 50 requested ms.
    pub fn sleep(&mut self, duration: Duration) -> Result<()> {
        self.session.sleep(duration)
    }
    /// Restart the idle interval and rearm its warning without changing the time balance.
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
    /// Wait for one decoded key. Use [Door::read_event] to retain the input source.
    pub fn read_key(&mut self) -> Result<Key> {
        Ok(self.read_event()?.key)
    }
    /// Wait for an event with one deadline across all bytes. A fractional
    /// millisecond rounds up. Zero selects [Self::poll_event]. An unfinished
    /// UTF-8 character survives a timeout. V6 reserves u32::MAX milliseconds.
    pub fn read_event_timeout(&mut self, timeout: Duration) -> Result<Option<InputEvent>> {
        self.session.read(Some(timeout))
    }
    /// Translate queued bytes without waiting for a sequence continuation.
    pub fn poll_input(&mut self) -> Result<Option<TimedInput>> {
        self.session.poll_input()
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
        let mut line = Line::new(self, capacity)?;
        loop {
            let event = self.read_event()?;
            if line.accept(self, event)? {
                return Ok(line.text);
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

// The blocking and async readers differ only in how they wait for each event.
pub(crate) struct Line {
    pub(crate) text: String,
    encoding: Encoding,
    capacity: usize,
    bytes: usize,
}

impl Line {
    pub(crate) fn new(door: &mut Door, capacity: usize) -> Result<Self> {
        if !(1..=65534).contains(&capacity) {
            return Err(Error::InvalidParameter("line capacity"));
        }
        Ok(Self {
            encoding: door.terminal()?.encoding,
            capacity,
            bytes: 0,
            text: String::with_capacity(capacity + 1),
        })
    }

    pub(crate) fn accept(&mut self, door: &mut Door, event: InputEvent) -> Result<bool> {
        let line = &mut self.text;
        let width = |c: char| {
            if self.encoding == Encoding::Utf8 {
                c.len_utf8()
            } else {
                1
            }
        };
        match event.key {
            Key::Char(end @ ('\r' | '\n')) => {
                if end == '\r' {
                    door.session.line_ended_at_cr(event.source);
                }
                door.println("")?;
                return Ok(true);
            }
            Key::Char('\x08' | '\x7f') | Key::Delete => {
                if let Some(last) = line.pop() {
                    self.bytes -= width(last);
                    door.print("\x08 \x08")?;
                }
            }
            Key::Char(c) if !c.is_control() && self.bytes + width(c) <= self.capacity => {
                door.print(c)?;
                self.bytes += width(c);
                line.push(c);
            }
            _ => {}
        }

        Ok(false)
    }
}
