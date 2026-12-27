use super::{failure, milliseconds, sys, text, Session};
use crate::{
    ByteEvent, ByteKey, Connection, Encoding, EncodingErrors, Error, InputEvent, InputMode,
    InputSource, InputWait, Key, Result,
};
use std::time::{Duration, Instant};

pub(super) fn extended(code: u8) -> Key {
    match u32::from(code) {
        sys::OD_KEY_F1..=sys::OD_KEY_F10 => Key::Function(code - sys::OD_KEY_F1 as u8 + 1),
        sys::OD_KEY_F11 => Key::Function(11),
        sys::OD_KEY_F12 => Key::Function(12),
        sys::OD_KEY_UP => Key::Up,
        sys::OD_KEY_DOWN => Key::Down,
        sys::OD_KEY_LEFT => Key::Left,
        sys::OD_KEY_RIGHT => Key::Right,
        sys::OD_KEY_INSERT => Key::Insert,
        sys::OD_KEY_DELETE => Key::Delete,
        sys::OD_KEY_HOME => Key::Home,
        sys::OD_KEY_END => Key::End,
        sys::OD_KEY_PGUP => Key::PageUp,
        sys::OD_KEY_PGDN => Key::PageDown,
        sys::OD_KEY_SHIFTTAB => Key::ShiftTab,
        _ => Key::Extended(code),
    }
}

#[derive(Clone, Copy)]
struct Sample {
    arrival: Duration,
    remote: bool,
    extended: bool,
    byte: u8,
}

impl Sample {
    fn source(self, local: bool) -> InputSource {
        if self.remote && !local {
            InputSource::Remote
        } else {
            InputSource::Local
        }
    }
}

#[derive(Default)]
pub(super) struct Decoder {
    utf8: Vec<u8>,
    replay: Option<Sample>,
    // Only a line read pairs CR with a subsequent LF. Keep the caller
    // and operator independent, including across timeouts.
    pub(super) after_cr: [bool; 2],
}
impl Decoder {
    pub(super) fn require_idle(&self) -> Result<()> {
        if self.utf8.is_empty() && self.replay.is_none() {
            Ok(())
        } else {
            Err(Error::Unsupported("pending decoded input"))
        }
    }
    fn take_byte(&mut self) -> Option<Sample> {
        if self.utf8.is_empty() {
            return None;
        }
        Some(Sample {
            remote: true,
            extended: false,
            arrival: Duration::ZERO,
            byte: self.utf8.remove(0),
        })
    }

    fn accept(
        &mut self,
        s: Sample,
        utf8: bool,
        local: bool,
        errors: EncodingErrors,
    ) -> Result<Option<InputEvent>> {
        let source = s.source(local);
        if std::mem::take(&mut self.after_cr[source as usize]) && !s.extended && s.byte == b'\n' {
            return Ok(None);
        }
        let key = if !s.remote || !utf8 {
            if s.extended {
                extended(s.byte)
            } else {
                Key::Char(text::character(s.byte))
            }
        } else if s.extended && self.utf8.is_empty() {
            extended(s.byte)
        } else {
            // A valid prefix has at most three bytes. Reprocess the first
            // non-continuation on the next read, including extended keys.
            if !s.extended {
                self.utf8.push(s.byte);
                match std::str::from_utf8(&self.utf8) {
                    Ok(text) => {
                        let key = Key::Char(text.chars().next().expect("one complete character"));
                        self.utf8.clear();
                        return Ok(Some(InputEvent { source, key }));
                    }
                    Err(e) if e.error_len().is_none() => return Ok(None),
                    Err(e) if e.error_len() == Some(self.utf8.len()) => {}
                    Err(_) => self.replay = Some(s),
                }
            } else {
                self.replay = Some(s)
            }
            self.utf8.clear();
            match errors {
                EncodingErrors::Replace => Key::Char('�'),
                EncodingErrors::Strict => return Err(Error::Encoding),
            }
        };
        Ok(Some(InputEvent { source, key }))
    }
}

#[derive(Clone, Copy)]
pub(crate) enum Wait {
    Relative(u32),
    Until(u32, u16),
}
fn add_ms(seconds: u32, fraction: u16, delta: u32) -> Result<(u32, u16)> {
    let total = u64::from(fraction) + u64::from(delta);
    let end = seconds
        .checked_add((total / 1000) as u32)
        .ok_or(Error::InvalidParameter("deadline"))?;
    Ok((end, (total % 1000) as u16))
}

impl Wait {
    pub(crate) fn relative(duration: Duration) -> Result<Self> {
        Ok(Self::Relative(milliseconds(duration)?))
    }

    pub(crate) fn until(deadline: Duration) -> Result<Self> {
        let ms = deadline.as_nanos().div_ceil(1_000_000);
        let seconds = u32::try_from(ms / 1000).map_err(|_| Error::InvalidParameter("deadline"))?;
        Ok(Self::Until(seconds, (ms % 1000) as u16))
    }
}

impl Session {
    fn prepare_read(
        &self,
        options: crate::ReadOptions,
        utf8: bool,
        default: Option<i32>,
    ) -> Result<sys::tODReadOptions> {
        self.decoder.require_idle()?;
        let mut flags = 0;
        if utf8 {
            flags |= sys::OD_READ_UTF8;
        }
        if options.echo {
            flags |= sys::OD_READ_ECHO;
        }
        if options.newline {
            flags |= sys::OD_READ_NEWLINE;
        }
        if options.no_edit {
            flags |= sys::OD_READ_NO_EDIT;
        }
        if options.discard {
            flags |= sys::OD_READ_DISCARD;
        }
        if options.cp437_only {
            flags |= sys::OD_READ_CP437_ONLY;
        }
        if options.controls {
            flags |= sys::OD_READ_CONTROLS;
        }
        if default.is_some() {
            flags |= sys::OD_READ_DEFAULT;
        }
        if self.decoder.after_cr[0] || options.after_cr[0] {
            flags |= sys::OD_READ_LOCAL_CR;
        }
        if self.decoder.after_cr[1] || options.after_cr[1] {
            flags |= sys::OD_READ_REMOTE_CR;
        }
        let (seconds, milliseconds) = match options.deadline.map(Wait::until).transpose()? {
            Some(Wait::Until(secs, ms)) => {
                flags |= sys::OD_READ_DEADLINE;
                (secs, ms)
            }
            _ => (0, 0),
        };
        let o = sys::tODReadOptions {
            flags: flags as u16,
            mask: options.mask,
            cancel: options.cancel,
            seconds,
            milliseconds,
            default_value: default.unwrap_or(0),
        };
        Ok(o)
    }

    fn completed_read(&mut self, status: u32, code: i16) -> Result<bool> {
        if status == sys::OD_READ_ERROR {
            return Err(failure("prompt", code));
        }
        self.decoder.after_cr = [false; 2];
        match status {
            sys::OD_READ_CANCELLED => Ok(false),
            sys::OD_READ_TIMEOUT => Err(Error::Timeout),
            sys::OD_READ_OK => Ok(true),
            _ => Err(Error::InvalidInput),
        }
    }

    pub(crate) fn pause(
        &mut self,
        message: &str,
        enter_only: bool,
        options: crate::ReadOptions,
        newline: bool,
        attribute: Option<u8>,
    ) -> Result<char> {
        let mut o = self.prepare_read(options, false, None)?;
        if !newline {
            o.flags |= sys::OD_PAUSE_INLINE as u16;
        }
        if let Some(attr) = attribute {
            o.flags |= sys::OD_PAUSE_ATTRIBUTE as u16;
            o.mask = attr;
        }
        let prompt = std::ffi::CString::new(text::encode(message, self.errors)?)
            .map_err(|_| Error::InvalidParameter("pause message"))?;
        let mut key = 0;
        // SAFETY: The prompt, options and writable key live through this call.
        let (status, code) = self.call(|ptr| unsafe {
            (*ptr).od_error = 0;
            sys::od_set_input_utf8((*ptr).od_cp437_to_utf8_out);
            let rc = sys::od_pause(
                &mut key,
                if message.is_empty() {
                    std::ptr::null()
                } else {
                    prompt.as_ptr()
                },
                enter_only.into(),
                &o,
            );
            sys::od_set_input_utf8(0);
            (rc as u32, (*ptr).od_error)
        })?;
        self.completed_read(status, code)?;
        char::from_u32(key).ok_or(Error::Encoding)
    }

    pub(crate) fn select_page(
        &mut self,
        items: &[&str],
        page: &crate::ChoicePage,
        options: crate::ReadOptions,
    ) -> Result<Option<(u32, bool)>> {
        if !(1..=9).contains(&items.len()) {
            return Err(Error::InvalidParameter("page count"));
        }
        let o = self.prepare_read(options, false, None)?;
        let encode = |s: &str| {
            std::ffi::CString::new(text::encode(s, self.errors)?)
                .map_err(|_| Error::InvalidParameter("selection text"))
        };
        let labels = items
            .iter()
            .copied()
            .map(encode)
            .collect::<Result<Vec<_>>>()?;
        let pointers = labels.iter().map(|s| s.as_ptr()).collect::<Vec<_>>();
        let previous = encode(&page.previous)?;
        let next = encode(&page.next)?;
        let quit = encode(&page.quit)?;
        let p = sys::tODChoicePage {
            first: page.first,
            total: page.total,
            size: page.size,
            label_attribute: page.label_attribute,
            prompt_attribute: page.prompt_attribute,
            previous: previous.as_ptr(),
            next: next.as_ptr(),
            quit: quit.as_ptr(),
        };
        let mut index = 0;
        // SAFETY: The labels, legends and exclusive index live through this call.
        let (status, code) = self.call(|ptr| unsafe {
            (*ptr).od_error = 0;
            sys::od_set_input_utf8((*ptr).od_cp437_to_utf8_out);
            let rc =
                sys::od_select_page(&mut index, pointers.as_ptr(), pointers.len() as u16, &p, &o);
            sys::od_set_input_utf8(0);
            (rc as u32, (*ptr).od_error)
        })?;
        let selected = status != sys::OD_READ_PAGE;
        let result = if selected { status } else { sys::OD_READ_OK };
        Ok(self
            .completed_read(result, code)?
            .then_some((index, selected)))
    }

    pub(crate) fn select(
        &mut self,
        items: &[&str],
        page_size: usize,
        options: crate::ReadOptions,
    ) -> Result<Option<usize>> {
        let o = self.prepare_read(options, false, None)?;
        if !(1..=65535).contains(&items.len()) || !(1..=9).contains(&page_size) {
            return Err(Error::InvalidParameter("selection size"));
        }
        let labels = items
            .iter()
            .map(|s| {
                std::ffi::CString::new(text::encode(s, self.errors)?)
                    .map_err(|_| Error::InvalidParameter("selection label"))
            })
            .collect::<Result<Vec<_>>>()?;
        let pointers = labels.iter().map(|s| s.as_ptr()).collect::<Vec<_>>();
        let mut index = 0;
        // SAFETY: Both vectors live through the synchronous call. The checked
        // length fits a WORD and the output index is exclusively borrowed.
        let (status, code) = self.call(|ptr| unsafe {
            (*ptr).od_error = 0;
            sys::od_set_input_utf8((*ptr).od_cp437_to_utf8_out);
            let rc = sys::od_select(
                &mut index,
                pointers.as_ptr(),
                pointers.len() as u16,
                page_size as u16,
                &o,
            );
            sys::od_set_input_utf8(0);
            (rc as u32, (*ptr).od_error)
        })?;
        Ok(self.completed_read(status, code)?.then_some(index as usize))
    }

    pub(crate) fn read_int(
        &mut self,
        range: std::ops::RangeInclusive<i32>,
        default: Option<i32>,
        invalid: Option<&str>,
        options: crate::ReadOptions,
    ) -> Result<Option<i32>> {
        let o = self.prepare_read(options, false, default)?;
        let message = invalid
            .map(|s| {
                std::ffi::CString::new(text::encode(s, self.errors)?)
                    .map_err(|_| Error::InvalidParameter("retry message"))
            })
            .transpose()?;
        let mut value = 0;
        // SAFETY: The output slot and immutable options and message remain
        // valid until the synchronous read returns on the owning thread.
        let (status, code) = self.call(|ptr| unsafe {
            (*ptr).od_error = 0;
            sys::od_set_input_utf8((*ptr).od_cp437_to_utf8_out);
            let msg = message.as_ref().map_or(std::ptr::null(), |s| s.as_ptr());
            let (min, max) = (*range.start(), *range.end());
            let result = sys::od_read_integer(
                &mut value,
                min,
                max,
                msg,
                &o,
                options.invalid_attribute.map_or(-1, i32::from),
            );
            sys::od_set_input_utf8(0);
            (result as u32, (*ptr).od_error)
        })?;
        Ok(self.completed_read(status, code)?.then_some(value))
    }

    pub(crate) fn read_prompt(
        &mut self,
        capacity: usize,
        choices: Option<&str>,
        utf8: bool,
        default: Option<char>,
        options: crate::ReadOptions,
    ) -> Result<Option<Vec<u8>>> {
        if !(1..=65534).contains(&capacity) {
            return Err(Error::InvalidParameter("prompt capacity"));
        }
        let keys = choices
            .map(std::ffi::CString::new)
            .transpose()
            .map_err(|_| Error::InvalidParameter("choices"))?;
        let o = self.prepare_read(options, utf8, default.map(|c| c as i32))?;
        let mut buf = vec![0u8; capacity + 1];
        // SAFETY: Exclusive live session. The buffer includes the terminator,
        // keys and options live through the call, and the native decoder
        // returns to byte mode before the binding takes another sample.
        let (status, code) = self.call(|ptr| unsafe {
            (*ptr).od_error = 0;
            sys::od_set_input_utf8((*ptr).od_cp437_to_utf8_out);
            let result = sys::od_read_prompt(
                buf.as_mut_ptr().cast(),
                buf.len() as u16,
                keys.as_ref().map_or(std::ptr::null(), |s| s.as_ptr()),
                &o,
            );
            sys::od_set_input_utf8(0);
            (result as u32, (*ptr).od_error)
        })?;
        if !self.completed_read(status, code)? {
            return Ok(None);
        }
        buf.truncate(
            buf.iter()
                .position(|b| *b == 0)
                .ok_or(Error::InvalidInput)?,
        );
        Ok(Some(buf))
    }

    fn clock(&mut self) -> Result<(u32, u16)> {
        let (mut seconds, mut fraction) = (0, 0);
        // SAFETY: Two distinct writable slots of the required size.
        self.command("session time", || unsafe {
            sys::od_get_time(&mut seconds, &mut fraction)
        })?;
        Ok((seconds, fraction))
    }

    pub(crate) fn elapsed(&mut self) -> Result<Duration> {
        let (s, ms) = self.clock()?;
        Ok(Duration::from_secs(s.into()) + Duration::from_millis(ms.into()))
    }

    pub(crate) fn wait(&mut self, timeout: Option<Duration>) -> Result<Wait> {
        let Some(time) = timeout else {
            return Ok(Wait::Relative(sys::OD_NO_TIMEOUT));
        };
        let delta = milliseconds(time)?;
        if delta == 0 {
            return Ok(Wait::Relative(0));
        }
        let (seconds, fraction) = self.clock()?;
        let (s, ms) = add_ms(seconds, fraction, delta)?;
        Ok(Wait::Until(s, ms))
    }
    pub(super) fn local(&mut self) -> Result<bool> {
        // SAFETY: Copy live flags by value, including Unix local stdio mode.
        self.call(|p| unsafe { (*p).od_force_local != 0 || (*p).baud == 0 })
    }
    pub(crate) fn connection(&mut self) -> Result<Connection> {
        if self.local()? {
            return Ok(Connection::Local);
        }
        // SAFETY: The carrier query uses the active transport. A clear error
        // field distinguishes carrier loss from a failed status query.
        let (ok, code) = self.call(|p| unsafe {
            (*p).od_error = 0;
            let ok = sys::od_carrier();
            (ok, (*p).od_error)
        })?;
        if ok != 0 {
            self.lost = false;
            Ok(Connection::Connected)
        } else if code == 0 {
            if !self.lost {
                super::notifications::disconnected();
                self.lost = true;
            }
            Ok(Connection::Disconnected)
        } else {
            Err(failure("carrier", code))
        }
    }
    pub(crate) fn sleep(&mut self, duration: Duration) -> Result<()> {
        let delay = Duration::from_millis(milliseconds(duration)?.into());
        let start = Instant::now();
        loop {
            let remaining = delay.saturating_sub(start.elapsed());
            let slice = milliseconds(remaining)?.min(50);
            // SAFETY: The bounded native delay takes no pointers.
            self.call(|_| unsafe { sys::od_sleep(slice) })?;
            self.poll()?;
            if start.elapsed() >= delay {
                return Ok(());
            }
        }
    }
    pub(crate) fn reset_inactivity(&mut self) -> Result<()> {
        // SAFETY: Active owner, no pointer arguments.
        self.boolean("reset inactivity", || unsafe { sys::od_reset_inactivity() })
    }
    pub(crate) fn pending(&mut self) -> Result<bool> {
        // SAFETY: Active owner, synchronous queue query.
        let pending = self.call(|_| unsafe { sys::od_key_pending() != 0 })?;
        Ok(pending || self.decoder.replay.is_some())
    }
    pub(crate) fn line_ended_at_cr(&mut self, source: InputSource) {
        self.decoder.after_cr[source as usize] = true;
    }
    pub(crate) fn clear_input(&mut self) -> Result<()> {
        // SAFETY: The native queue is owned by this session.
        self.command("clear input", || unsafe { sys::od_clear_keybuffer() })?;
        self.decoder = Decoder::default();
        // SAFETY: The active session owns the replay slot.
        unsafe { sys::od_set_input_pending(0) };
        Ok(())
    }

    fn sample(&mut self, wait: Wait, flags: u16) -> Result<Option<Sample>> {
        self.timed_sample(wait, flags, false)
    }
    fn timed_sample(
        &mut self,
        wait: Wait,
        flags: u16,
        incremental: bool,
    ) -> Result<Option<Sample>> {
        let (mut seconds, mut ms) = (0, 0);
        let mut event = sys::tODInputEvent {
            EventType: sys::EVENT_CHARACTER,
            bFromRemote: 0,
            chKeyPress: 0,
            btFlags: 0,
            dwCodePoint: 0,
        };
        // SAFETY: The exclusive writable event outlives each synchronous wait.
        // The global diagnostic slot remains allocated even after nested exit.
        let (ok, code) = self.call(|ptr| unsafe {
            (*ptr).od_error = 0;
            if incremental {
                let ok = sys::od_poll_input(&mut event, flags, &mut seconds, &mut ms);
                return (ok, (*ptr).od_error);
            }
            let ok = match wait {
                Wait::Until(s, ms) => sys::od_get_input_until(&mut event, s, ms, flags),
                Wait::Relative(ms) => sys::od_get_input(&mut event, ms, flags),
            };
            if ok != 0 {
                sys::od_get_input_time(&mut seconds, &mut ms);
            }
            (ok, (*ptr).od_error)
        })?;
        if ok == 0 {
            if code != 0 {
                return Err(failure("input", code));
            }
            if self.connection()? == Connection::Disconnected {
                if !self.line_settings()?.carrier_detection {
                    return Err(Error::Disconnected);
                }
                // Only the kernel knows whether a final sequence still needs
                // decoding before it can record carrier loss.
                self.poll()?;
            }
            return Ok(None);
        }
        Ok(Some(Sample {
            arrival: Duration::from_secs(seconds.into()) + Duration::from_millis(ms.into()),
            remote: event.bFromRemote != 0,
            extended: event.EventType == sys::EVENT_EXTENDED_KEY,
            byte: event.chKeyPress as u8,
        }))
    }
    pub(crate) fn byte_event(
        &mut self,
        mode: InputMode,
        wait: InputWait,
    ) -> Result<Option<ByteEvent>> {
        let cp437 = matches!(mode, InputMode::Cp437 | InputMode::Cp437RawControl);
        let flags = match mode {
            InputMode::Normal | InputMode::Cp437 => sys::GETIN_NORMAL,
            InputMode::RawControl | InputMode::Cp437RawControl => sys::GETIN_RAWCTRL,
            InputMode::Raw => sys::GETIN_RAW,
        };
        let wait = match wait {
            InputWait::Forever => Wait::Relative(sys::OD_NO_TIMEOUT),
            InputWait::Poll => Wait::Relative(0),
            InputWait::Timeout(duration) if cp437 => self.wait(Some(duration))?,
            InputWait::Timeout(duration) => Wait::Relative(milliseconds(duration)?),
            InputWait::Until(end) => Wait::until(end)?,
        };
        if cp437 {
            return self.decoded(wait, Some(flags), None, |event| {
                let key = match event.key {
                    Key::Char(ch) => ByteKey::Byte(text::cp437_byte(ch)?),
                    key => ByteKey::Extended(key),
                };
                Some(ByteEvent {
                    source: event.source,
                    key,
                })
            });
        }
        if self.decoder.replay.is_some() {
            return Err(Error::Unsupported("pending decoded input"));
        }
        if let Wait::Until(s, ms) = wait {
            if !self.decoder.utf8.is_empty() && self.clock()? >= (s, ms) {
                return Ok(None);
            }
        }
        let sample = match self.decoder.take_byte() {
            Some(s) => s,
            None => match self.sample(wait, flags as u16)? {
                Some(s) => s,
                None => return Ok(None),
            },
        };
        let source = sample.source(self.local()?);
        self.decoder.after_cr[source as usize] = false;
        let key = if sample.extended {
            ByteKey::Extended(extended(sample.byte))
        } else {
            ByteKey::Byte(sample.byte)
        };
        Ok(Some(ByteEvent { source, key }))
    }

    pub(crate) fn last_key_source(&mut self) -> Result<InputSource> {
        // SAFETY: Exclusive access, copy the queue flag by value.
        self.call(|ptr| unsafe {
            if (*ptr).od_last_input == 0 {
                InputSource::Remote
            } else {
                InputSource::Local
            }
        })
    }

    pub(crate) fn key_byte(&mut self, wait: bool) -> Result<u8> {
        self.decoder.require_idle()?;
        // SAFETY: Active session, shared native queue, no borrowed buffers.
        let byte = self.call(|_| unsafe { sys::od_get_key(wait.into()) as u8 })?;
        self.decoder.after_cr = [false; 2];
        Ok(byte)
    }

    pub(crate) fn answer_byte(&mut self, choices: &[u8]) -> Result<u8> {
        if choices.iter().all(|b| *b == b'\n') {
            return Err(Error::InvalidParameter("choices"));
        }
        let choices =
            std::ffi::CString::new(choices).map_err(|_| Error::InvalidParameter("choices"))?;
        self.decoder.require_idle()?;
        // SAFETY: Nonempty terminated choices remain live throughout the wait.
        let byte = self.call(|_| unsafe { sys::od_get_answer(choices.as_ptr()) as u8 })?;
        self.decoder.after_cr = [false; 2];
        Ok(byte)
    }

    pub(crate) fn read_raw(
        &mut self,
        bytes: &mut [u8],
        timeout: Option<Duration>,
    ) -> Result<usize> {
        if bytes.is_empty() {
            return Ok(0);
        }
        if self.decoder.replay.is_some() {
            return Err(Error::Unsupported("pending decoded input"));
        }
        if self.local()? {
            return Err(Error::Unsupported("raw input requires a remote connection"));
        }
        let mut wait = self.wait(timeout)?;
        for (index, byte) in bytes.iter_mut().enumerate() {
            let next = match self.decoder.take_byte() {
                Some(s) => Ok(Some(s)),
                None => self.sample(wait, sys::GETIN_RAW as u16),
            };
            let result = match next {
                Ok(Some(s)) if s.remote && !s.extended => {
                    self.decoder.after_cr[InputSource::Remote as usize] = false;
                    *byte = s.byte;
                    wait = Wait::Relative(0);
                    continue;
                }
                Ok(Some(s)) => {
                    self.decoder.replay = Some(s);
                    // SAFETY: Keep this operator event live until the next decoded read.
                    unsafe { sys::od_set_input_pending(1) };
                    Error::Unsupported("pending operator key")
                }
                Ok(None) => Error::Timeout,
                Err(error) => error,
            };
            return if index == 0 { Err(result) } else { Ok(index) };
        }
        Ok(bytes.len())
    }

    pub(crate) fn read(&mut self, timeout: Option<Duration>) -> Result<Option<InputEvent>> {
        let wait = self.wait(timeout)?;
        self.decoded(wait, None, None, Some)
    }

    pub(crate) fn read_until(&mut self, deadline: Duration) -> Result<Option<InputEvent>> {
        self.decoded(Wait::until(deadline)?, None, None, Some)
    }

    pub(crate) fn poll_input(&mut self) -> Result<Option<crate::TimedInput>> {
        let mut arrival = Duration::ZERO;
        let event = self.decoded(Wait::Relative(0), None, Some(&mut arrival), Some)?;
        Ok(event.map(|event| crate::TimedInput { event, arrival }))
    }

    // All skipped characters and continuation bytes share a single deadline.
    // Only text reads fold CRLF and apply the session's decoding policy.
    fn decoded<T>(
        &mut self,
        wait: Wait,
        cp437_flags: Option<u32>,
        mut arrival: Option<&mut Duration>,
        convert: impl Fn(InputEvent) -> Option<T>,
    ) -> Result<Option<T>> {
        let cp437 = cp437_flags.is_some();
        let flags = cp437_flags.unwrap_or(sys::GETIN_RAWCTRL);
        if let Wait::Until(s, ms) = wait {
            if (self.decoder.replay.is_some() || !self.decoder.utf8.is_empty())
                && self.clock()? >= (s, ms)
            {
                return Ok(None);
            }
        }
        let utf8 = self.terminal()?.encoding == Encoding::Utf8;
        let local = self.local()?;
        let errors = if cp437 {
            EncodingErrors::Replace
        } else {
            self.errors
        };
        let mut polls = 0;
        loop {
            if cp437 && matches!(wait, Wait::Relative(0)) {
                if polls == 64 {
                    return Ok(None);
                }
                polls += 1;
            }
            // A wire read may have taken the lead byte from a saved prefix.
            if self.decoder.utf8.first().is_some_and(|b| *b < 0xc2) {
                self.decoder.utf8.remove(0);
                if cp437 {
                    continue;
                }
                if errors == EncodingErrors::Strict {
                    return Err(Error::Encoding);
                }
                return Ok(convert(InputEvent {
                    source: if local {
                        InputSource::Local
                    } else {
                        InputSource::Remote
                    },
                    key: Key::Char('�'),
                }));
            }
            let sample = match self.decoder.replay.take() {
                Some(s) => {
                    // SAFETY: This session has taken its only saved event.
                    unsafe { sys::od_set_input_pending(0) };
                    s
                }
                None => match self.timed_sample(wait, flags as u16, arrival.is_some())? {
                    Some(s) => s,
                    None => return Ok(None),
                },
            };
            if let Some(out) = arrival.as_deref_mut() {
                *out = sample.arrival;
            }
            if cp437 {
                self.decoder.after_cr[sample.source(local) as usize] = false;
            }
            let decoded = self.decoder.accept(sample, utf8, local, errors);
            if self.decoder.replay.is_some() {
                // SAFETY: The active decoder owns the replay slot, including on a strict error.
                unsafe { sys::od_set_input_pending(1) };
            }
            if let Some(event) = decoded?.and_then(&convert) {
                return Ok(Some(event));
            }
        }
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn input_sources_do_not_share_a_decoder() {
        let mut decoder = Decoder::default();
        let decode = |d: &mut Decoder, remote, extended, byte| {
            d.accept(
                Sample {
                    remote,
                    extended,
                    arrival: Duration::ZERO,
                    byte,
                },
                true,
                false,
                EncodingErrors::Strict,
            )
        };
        assert_eq!(decode(&mut decoder, true, false, 0xc3).unwrap(), None);
        assert_eq!(
            decode(&mut decoder, false, false, 0x82).unwrap(),
            Some(InputEvent {
                source: InputSource::Local,
                key: Key::Char('é')
            })
        );
        assert_eq!(
            decode(&mut decoder, false, true, 133).unwrap().unwrap().key,
            Key::Function(11)
        );
        assert_eq!(
            decode(&mut decoder, true, false, 0xa9).unwrap(),
            Some(InputEvent {
                source: InputSource::Remote,
                key: Key::Char('é')
            })
        );
        decoder.after_cr[InputSource::Remote as usize] = true;
        let local_lf = decode(&mut decoder, false, false, b'\n').unwrap().unwrap();
        assert_eq!(local_lf.key, Key::Char('\n'));
        assert_eq!(decode(&mut decoder, true, false, b'\n').unwrap(), None);
        decoder.after_cr[InputSource::Local as usize] = true;
        let extended_lf = decode(&mut decoder, false, true, b'\n').unwrap().unwrap();
        assert_eq!(extended_lf.key, Key::Extended(b'\n'));
        assert_eq!(extended(0xfe), Key::Extended(0xfe));
    }
    #[test]
    fn absolute_deadline_and_native_limits() {
        assert_eq!(add_ms(3, 999, 2).unwrap(), (4, 1));
        assert!(add_ms(u32::MAX, 999, 1).is_err());
        assert_eq!(milliseconds(Duration::from_nanos(1)).unwrap(), 1);
        assert_eq!(
            milliseconds(Duration::from_millis(u32::MAX as u64 - 1)).unwrap(),
            u32::MAX - 1
        );
        assert!(milliseconds(Duration::from_millis(u32::MAX as u64)).is_err());
    }
}
