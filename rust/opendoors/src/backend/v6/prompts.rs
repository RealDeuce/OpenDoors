use super::{sys, text, Session};
use crate::{DoorBuilder, EncodingErrors, Error, LogMessage, PageKeys, Prompt, Result};
use std::ffi::{c_char, CStr, CString};

/// Specify the only possible conversions and their largest expansions.
/// Percent signs in user text never reach a format parser unescaped.
fn fields(key: Prompt) -> &'static [(&'static str, &'static str, usize)] {
    use Prompt::*;
    match key {
        TimeWarning | TimeLeft => &[("minutes", "%d", 6)],
        StatusCaller => &[
            ("name", "%s", 35),
            ("location", "%s", 25),
            ("baud", "%lu", 10),
        ],
        Log(LogMessage::Entry) => &[("name", "%s", 35)],
        Log(LogMessage::ChatReason) => &[("reason", "%s", 77)],
        Log(LogMessage::ExitCode) => &[("code", "%d", 11)],
        _ => &[],
    }
}

fn format(key: Prompt, input: &[u8]) -> Result<Vec<u8>> {
    let mut expected = fields(key).iter();
    if expected.len() == 0 {
        return Ok(input.to_vec());
    }
    let invalid = || Error::InvalidParameter("message template");
    let mut out = Vec::new();
    let mut size = 0;
    let mut bytes = input.iter().copied().peekable();
    while let Some(b) = bytes.next() {
        match b {
            b'{' | b'}' if bytes.peek() == Some(&b) => {
                bytes.next();
                out.push(b)
            }
            b'{' => {
                let (name, spec, max) = expected.next().ok_or_else(invalid)?;
                let mut token = Vec::new();
                loop {
                    let byte = bytes.next().ok_or_else(invalid)?;
                    if byte == b'}' {
                        break;
                    }
                    token.push(byte);
                }
                if token == b"minutes:4" && *name == "minutes" {
                    out.extend_from_slice(b"%4d")
                } else if token == name.as_bytes() {
                    out.extend_from_slice(spec.as_bytes())
                } else {
                    return Err(invalid());
                }
                size += max;
                continue;
            }
            b'}' => return Err(invalid()),
            b'%' => out.extend_from_slice(b"%%"),
            _ => out.push(b),
        }
        size += 1;
    }
    if expected.len() != 0
        || (key == Prompt::TimeWarning && size >= 80)
        || (matches!(key, Prompt::Log(_)) && size >= 1025)
    {
        return Err(invalid());
    }
    Ok(out)
}

fn validate(key: Prompt) -> Result<()> {
    if matches!(key, Prompt::Month(0 | 13..) | Prompt::Day(7..)) {
        return Err(Error::InvalidParameter("calendar index"));
    }
    Ok(())
}

pub(super) struct Message {
    key: Prompt,
    storage: Option<CString>,
    value: Option<String>,
}

impl Message {
    fn new(key: Prompt, value: Option<&str>, errors: EncodingErrors) -> Result<Self> {
        validate(key)?;
        let Some(s) = value else {
            if !matches!(
                key,
                Prompt::BeforeChat
                    | Prompt::AfterChat
                    | Prompt::BeforeShell
                    | Prompt::AfterShell
                    | Prompt::HangingUp
            ) {
                return Err(Error::InvalidParameter("required message"));
            }
            return Ok(Self {
                key,
                storage: None,
                value: None,
            });
        };
        let bytes = text::encode(s, errors)?;
        if (key == Prompt::Continue && bytes.len() > 255)
            || (matches!(key, Prompt::Log(_) | Prompt::Day(_) | Prompt::Month(_))
                && s.chars().any(char::is_control))
        {
            return Err(Error::InvalidParameter("message"));
        }
        let storage =
            CString::new(format(key, &bytes)?).map_err(|_| Error::InvalidParameter("message"))?;
        Ok(Self {
            key,
            storage: Some(storage),
            value: Some(bytes.into_iter().map(text::character).collect()),
        })
    }

    pub(super) fn prepare(b: &DoorBuilder) -> Result<Vec<Self>> {
        b.prompts
            .iter()
            .map(|(k, v)| Self::new(*k, Some(v), b.encoding_errors))
            .collect()
    }
}

impl Session {
    pub(super) fn install_message(&mut self, message: Message) -> Result<()> {
        let key = message.key;
        let address = message
            .storage
            .as_ref()
            .map_or(std::ptr::null_mut(), |s| s.as_ptr().cast_mut());
        self.prompts.reserve(1);
        // SAFETY: Validation bounds every index. V6 only reads these strings.
        // Each allocation survives all native calls until replacement or exit.
        self.call(|ptr| unsafe { slot(ptr, key).write_unaligned(address) })?;
        self.prompts.retain(|m| m.key != key);
        self.prompts.push(message);
        Ok(())
    }
    pub(super) fn custom_warning(&self) -> bool {
        self.prompts
            .iter()
            .any(|m| m.key == Prompt::InactivityWarning)
    }
    pub(crate) fn set_prompt(&mut self, k: Prompt, value: Option<&str>) -> Result<()> {
        self.install_message(Message::new(k, value, self.errors)?)
    }
    pub(crate) fn prompt(&mut self, k: Prompt) -> Result<Option<String>> {
        validate(k)?;
        // SAFETY: Native defaults are terminated static strings. Our
        // replacements have the session's lifetime. Copy while still active.
        let raw = self.call(|ptr| unsafe { slot(ptr, k).read_unaligned() })?;
        if let Some(m) = self.prompts.iter().find(|m| m.key == k) {
            return Ok(m.value.clone());
        }
        if raw.is_null() {
            return Ok(None);
        }
        // SAFETY: Only native default pointers can reach this point.
        let bytes = unsafe { CStr::from_ptr(raw) }.to_bytes();
        let mut s: String = bytes.iter().copied().map(text::character).collect();
        if k == Prompt::TimeLeft {
            s = s.replace("%4d", "{minutes:4}")
        }
        for (name, spec, _) in fields(k) {
            s = s.replacen(spec, &format!("{{{name}}}"), 1);
        }
        Ok(Some(s))
    }
    pub(crate) fn page_keys(&mut self) -> Result<PageKeys> {
        // SAFETY: Copy three single-byte settings by value.
        self.call(|ptr| unsafe {
            PageKeys {
                yes: text::character((*ptr).od_continue_yes as u8),
                no: text::character((*ptr).od_continue_no as u8),
                nonstop: text::character((*ptr).od_continue_nonstop as u8),
            }
        })
    }
    pub(crate) fn set_page_keys(&mut self, k: PageKeys) -> Result<()> {
        let enc = |c| text::encode_char(c, EncodingErrors::Strict).map(|v| v as c_char);
        let (yes, no, nonstop) = (enc(k.yes)?, enc(k.no)?, enc(k.nonstop)?);
        // SAFETY: No call can observe a partial update.
        self.call(|ptr| unsafe {
            (*ptr).od_continue_yes = yes;
            (*ptr).od_continue_no = no;
            (*ptr).od_continue_nonstop = nonstop;
        })
    }
}

unsafe fn slot(ptr: *mut sys::tODControl, key: Prompt) -> *mut *mut c_char {
    use Prompt::*;
    // SAFETY: Caller validates indices and owns the live control block.
    // Compute addresses without forming references to packed members.
    unsafe {
        match key {
            AfterChat => &raw mut (*ptr).od_after_chat,
            AfterShell => &raw mut (*ptr).od_after_shell,
            BeforeChat => &raw mut (*ptr).od_before_chat,
            BeforeShell => &raw mut (*ptr).od_before_shell,
            ChatReason => &raw mut (*ptr).od_chat_reason,
            Continue => &raw mut (*ptr).od_continue,
            HangingUp => &raw mut (*ptr).od_hanging_up,
            Exiting => &raw mut (*ptr).od_exiting,
            Help => &raw mut (*ptr).od_help_text,
            Help2 => &raw mut (*ptr).od_help_text2,
            InactivityWarning => &raw mut (*ptr).od_inactivity_warning,
            InactivityTimeout => &raw mut (*ptr).od_inactivity_timeout,
            NoKeyboard => &raw mut (*ptr).od_no_keyboard,
            NoSysop => &raw mut (*ptr).od_no_sysop,
            NoResponse => &raw mut (*ptr).od_no_response,
            NoTime => &raw mut (*ptr).od_no_time,
            Offline => &raw mut (*ptr).od_offline,
            Paging => &raw mut (*ptr).od_paging,
            PressKey => &raw mut (*ptr).od_press_key,
            SendingRip => &raw mut (*ptr).od_sending_rip,
            StatusTop => &raw mut (*ptr).od_status_line[0],
            StatusCaller => &raw mut (*ptr).od_status_line[1],
            StatusBottom => &raw mut (*ptr).od_status_line[2],
            SysopNext => &raw mut (*ptr).od_sysop_next,
            TimeLeft => &raw mut (*ptr).od_time_left,
            TimeWarning => &raw mut (*ptr).od_time_warning,
            WantChat => &raw mut (*ptr).od_want_chat,
            Day(d) => &raw mut (*ptr).od_day[d as usize],
            Month(m) => &raw mut (*ptr).od_month[m as usize - 1],
            Log(m) => &raw mut (*ptr).od_logfile_messages[m as usize],
        }
    }
}
