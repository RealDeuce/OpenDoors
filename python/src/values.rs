//! Copy values across the boundary. Never lend native record storage to Python.
use opendoors::*;
use pyo3::{
    exceptions::*,
    prelude::*,
    types::{PyBool, PyBytes, PyDict, PyTuple},
    IntoPyObjectExt,
};
use std::{path::PathBuf, time::Duration};

pub type Object = Py<PyAny>;
pub type Value<'py> = Bound<'py, PyAny>;

pub fn class<'py>(py: Python<'py>, name: &str) -> PyResult<Value<'py>> {
    py.import("opendoors")?.getattr(name)
}
pub fn invalid(name: &str) -> PyErr {
    PyValueError::new_err(format!("invalid {name}"))
}

pub trait Read: Sized {
    fn read(value: &Value<'_>) -> PyResult<Self>;
}
pub trait Write {
    fn object(&self, py: Python<'_>) -> PyResult<Object>;
}
pub fn field<T: Read>(v: &Value<'_>, k: &str) -> PyResult<T> {
    T::read(&v.getattr(k)?)
}

macro_rules! scalar {
    ($($t:ty),*) => {$(
        impl Read for $t {
            fn read(v: &Value<'_>) -> PyResult<Self> {
                if v.is_instance_of::<PyBool>() && stringify!($t) != "bool" {
                    return Err(PyTypeError::new_err("expected integer, got bool"));
                }
                v.extract::<Self>().map_err(Into::into)
            }
        }
        impl Write for $t {
            fn object(&self, py: Python<'_>) -> PyResult<Object> {
                self.into_py_any(py)
            }
        }
    )*}
}
scalar!(
    bool,
    u8,
    u16,
    u32,
    i16,
    i32,
    usize,
    char,
    String,
    Duration,
    PathBuf,
    (u32, u32)
);
impl<T: Read> Read for Option<T> {
    fn read(v: &Value<'_>) -> PyResult<Self> {
        if v.is_none() {
            Ok(None)
        } else {
            T::read(v).map(Some)
        }
    }
}
impl<T: Write> Write for Option<T> {
    fn object(&self, py: Python<'_>) -> PyResult<Object> {
        self.as_ref()
            .map_or_else(|| Ok(py.None()), |v| v.object(py))
    }
}
impl Read for Vec<u8> {
    fn read(v: &Value<'_>) -> PyResult<Self> {
        Ok(v.cast::<PyBytes>()?.as_bytes().to_vec())
    }
}
impl Write for Vec<u8> {
    fn object(&self, py: Python<'_>) -> PyResult<Object> {
        PyBytes::new(py, self).into_py_any(py)
    }
}
impl<const N: usize> Read for [u8; N] {
    fn read(v: &Value<'_>) -> PyResult<Self> {
        Vec::<u8>::read(v)?
            .try_into()
            .map_err(|_| invalid("byte count"))
    }
}
impl<const N: usize> Write for [u8; N] {
    fn object(&self, py: Python<'_>) -> PyResult<Object> {
        PyBytes::new(py, self).into_py_any(py)
    }
}
macro_rules! array {
    ($t:ty) => {
        impl<const N: usize> Read for [$t; N] {
            fn read(v: &Value<'_>) -> PyResult<Self> {
                v.cast::<PyTuple>()?
                    .iter()
                    .map(|x| <$t>::read(&x))
                    .collect::<PyResult<Vec<_>>>()?
                    .try_into()
                    .map_err(|_| invalid("element count"))
            }
        }
        impl<const N: usize> Write for [$t; N] {
            fn object(&self, py: Python<'_>) -> PyResult<Object> {
                let items = self
                    .iter()
                    .map(|x| x.object(py))
                    .collect::<PyResult<Vec<_>>>()?;
                PyTuple::new(py, items)?.into_py_any(py)
            }
        }
    };
}
array!(i16);
array!(String);
array!(OperatorKey);
impl<T: Read> Read for Secret<T> {
    fn read(v: &Value<'_>) -> PyResult<Self> {
        Ok(Self::new(T::read(&v.call_method0("expose")?)?))
    }
}
impl<T: Write> Write for Secret<T> {
    fn object(&self, py: Python<'_>) -> PyResult<Object> {
        Ok(class(py, "Secret")?
            .call1((self.expose().object(py)?,))?
            .unbind())
    }
}

macro_rules! snapshot {
    ($t:ident: $($k:ident),+) => {
        impl Write for $t {
            fn object(&self, py: Python<'_>) -> PyResult<Object> {
                let data = PyDict::new(py);
                $(data.set_item(stringify!($k), self.$k.object(py)?)?;)+
                snapshot!(@identity self, py, data, $t);
                Ok(class(py, stringify!($t))?.call((), Some(&data))?.unbind())
            }
        }
    };
    (@identity $s:ident, $py:ident, $d:ident, User) => {
        $d.set_item("id", $s.id.as_ref().map(|id| PyBytes::new($py, id.as_bytes())))?;
        $d.set_item("name_bytes", PyBytes::new($py, $s.name_bytes()))?;
    };
    (@identity $s:ident, $py:ident, $d:ident, $other:ident) => {};
}
macro_rules! record {
    ($t:ident: $($k:ident),+) => {
        snapshot!($t: $($k),+);
        impl Read for $t {
            fn read(v: &Value<'_>) -> PyResult<Self> {
                Ok(Self { $($k: field(v, stringify!($k))?),+ })
            }
        }
    }
}
// Non-exhaustive Rust snapshots must be updated from an existing value.
pub trait Edit {
    fn update(&mut self, v: &Value<'_>) -> PyResult<()>;
}
macro_rules! editable {
    ($t:ident: $($k:ident),+) => {
        snapshot!($t: $($k),+);
        impl Edit for $t {
            fn update(&mut self, v: &Value<'_>) -> PyResult<()> {
                $(self.$k = field(v, stringify!($k))?;)+
                Ok(())
            }
        }
    }
}
macro_rules! special {
    ($t:ident: $($k:ident),+) => {
        impl Read for $t {
            fn read(v: &Value<'_>) -> PyResult<Self> {
                if !v.is_instance(&class(v.py(), stringify!($t))?)? {
                    return Self::other(v);
                }
                match v.getattr("value")?.extract::<&str>()? {
                    $(stringify!($k) => Ok(Self::$k),)+
                    _ => Err(invalid(stringify!($t)))
                }
            }
        }
    }
}
trait Other: Sized {
    fn other(v: &Value<'_>) -> PyResult<Self>;
}
macro_rules! choice {
    ($t:ident: $($k:ident),+) => {
        special!($t: $($k),+);
        impl Other for $t {
            fn other(_: &Value<'_>) -> PyResult<Self> {
                Err(PyTypeError::new_err(concat!("expected ", stringify!($t))))
            }
        }
        impl Write for $t {
            fn object(&self, py: Python<'_>) -> PyResult<Object> {
                let name = match self {
                    $(Self::$k => stringify!($k),)+
                };
                Ok(class(py, stringify!($t))?.call1((name,))?.unbind())
            }
        }
    }
}
macro_rules! numbered {
    ($t:ident: $($k:ident),+) => {
        special!($t: $($k),+);
        impl Other for $t {
            fn other(v: &Value<'_>) -> PyResult<Self> {
                Ok(Self::Other(u8::read(v)?))
            }
        }
        impl Write for $t {
            fn object(&self, py: Python<'_>) -> PyResult<Object> {
                #[allow(unreachable_patterns)]
                let name = match self {
                    $(Self::$k => stringify!($k),)+
                    Self::Other(n) => return n.object(py),
                    _ => return Err(invalid(stringify!($t))),
                };
                Ok(class(py, stringify!($t))?.call1((name,))?.unbind())
            }
        }
    }
}
macro_rules! selection {
    ($t:ident: $($k:ident),+) => {
        impl Write for $t {
            fn object(&self, py: Python<'_>) -> PyResult<Object> {
                let name = match self {
                    $(Self::$k => stringify!($k),)+
                    Self::Selected(n) => return n.object(py),
                };
                Ok(class(py, stringify!($t))?.call1((name,))?.unbind())
            }
        }
    }
}
impl Other for WindowShow {
    fn other(v: &Value<'_>) -> PyResult<Self> {
        Ok(Self::Command(i32::read(v)?))
    }
}
impl Other for WindowIcon {
    fn other(v: &Value<'_>) -> PyResult<Self> {
        if let Ok(name) = v.extract::<String>() {
            Ok(Self::NamedResource(name))
        } else {
            Ok(Self::Resource(u16::read(v)?))
        }
    }
}
impl Other for Prompt {
    fn other(v: &Value<'_>) -> PyResult<Self> {
        if let Ok(m) = LogMessage::read(v) {
            return Ok(Self::Log(m));
        }
        let (name, n) = v.extract::<(String, u8)>()?;
        match name.as_str() {
            "Day" => Ok(Self::Day(n)),
            "Month" => Ok(Self::Month(n)),
            _ => Err(invalid("prompt")),
        }
    }
}
impl Other for MissingFile {
    fn other(v: &Value<'_>) -> PyResult<Self> {
        Ok(Self::Custom(CustomLogin::read(v)?))
    }
}
impl Write for WindowIcon {
    fn object(&self, py: Python<'_>) -> PyResult<Object> {
        match self {
            Self::Resource(n) => n.object(py),
            Self::NamedResource(n) => n.object(py),
            _ => Ok(class(py, "WindowIcon")?
                .call1((format!("{self:?}"),))?
                .unbind()),
        }
    }
}
impl Write for WindowShow {
    fn object(&self, py: Python<'_>) -> PyResult<Object> {
        match self {
            Self::Command(n) => n.object(py),
            _ => Ok(class(py, "WindowShow")?
                .call1((format!("{self:?}"),))?
                .unbind()),
        }
    }
}
impl Read for GraphicsMode {
    fn read(v: &Value<'_>) -> PyResult<Self> {
        match v.extract::<&str>()? {
            "off" => Ok(Self::Off),
            "ansi" => Ok(Self::Ansi),
            "avatar" => Ok(Self::Avatar),
            "rip" => Ok(Self::Rip),
            _ => Err(invalid("graphics")),
        }
    }
}
impl Read for Encoding {
    fn read(v: &Value<'_>) -> PyResult<Self> {
        match v.extract::<&str>()? {
            "utf-8" => Ok(Self::Utf8),
            "cp437" => Ok(Self::Cp437),
            _ => Err(invalid("encoding")),
        }
    }
}
impl Write for Encoding {
    fn object(&self, py: Python<'_>) -> PyResult<Object> {
        let name = match self {
            Self::Utf8 => "UTF8",
            Self::Cp437 => "CP437",
            _ => return Err(invalid("encoding")),
        };
        Ok(class(py, "Encoding")?.getattr(name)?.unbind())
    }
}
macro_rules! vocabulary {
    ($t:ident) => {
        impl Read for $t {
            fn read(v: &Value<'_>) -> PyResult<Self> {
                let name = v.extract::<&str>()?;
                Self::ALL
                    .into_iter()
                    .find(|k| k.default_name() == name)
                    .ok_or_else(|| invalid(stringify!($t)))
            }
        }
    };
}
vocabulary!(ConfigKeyword);
vocabulary!(CustomLine);
record!(Inactivity: timeout, warning);
record!(Rect: left, top, right, bottom);
record!(Cell: character, attribute);
numbered!(EventStatus: Deleted, Enabled, Disabled);
numbered!(DropFileFormat:
    DorInfo, ExitInfo, RemoteAccess1, RemoteAccess2, QuickBbs275, Chain, Spitfire, CallInfo,
    Gap, DoorWay, Wildcat, TriBbs, Door32, BbsDev, DoorDrop, Custom, None
);
numbered!(CommMethod: Local, Fossil, Internal, Win32, Door32, Socket, Stdio);
numbered!(FifoTrigger: Default, One, Four, Eight, Fourteen);
choice!(FlowControl: Default, RtsCts, None);
choice!(Feature:
    DropFiles, CarrierDetection, TimeLimit, LocalOverride, DriverRate, LocalInput, OperatorKeys,
    DtrScript, NamePrompt
);
choice!(PagePolicy: Never, Always, Hours);
choice!(StatusLine:
    Normal, Alternate1, Alternate2, Alternate3, Alternate4, Alternate5, Alternate6, Alternate7,
    Hidden
);
special!(WindowShow: Default, Minimized);
special!(WindowIcon: Application, Information, Warning, Error, Question, Shield);
choice!(ColorWord:
    Black, Blue, Green, Cyan, Red, Magenta, Yellow, White, Brown, Grey, Bright, Flashing
);
choice!(EditAction: Accepted, Cancelled, Previous, Next);
choice!(TextFormat: Paragraphs, Lines, NoWordWrap, Ftsc);
choice!(MenuAction: Resume, Exit);
choice!(InputMode: Normal, RawControl, Raw, Cp437, Cp437RawControl);
choice!(ScrollMode: Clear, Overwrite);
choice!(LogMessage:
    CarrierLost, Hangup, TimeExpired, Inactivity, ReturnToBbs, ExitCode, BeforeShell,
    AfterShell, Paging, BeforeChat, AfterChat, Entry, ChatReason, Exit
);
special!(Prompt:
    AfterChat, AfterShell, BeforeChat, BeforeShell, ChatReason, Continue, HangingUp, Exiting,
    Help, Help2, InactivityWarning, InactivityTimeout, NoKeyboard, NoSysop, NoResponse, NoTime,
    Offline, Paging, PressKey, SendingRip, StatusTop, StatusCaller, StatusBottom, SysopNext,
    TimeLeft, TimeWarning, WantChat
);
choice!(ChatDecision: Enter, Cancel);
special!(MissingFile: Continue, Local);
choice!(MenuWait: DuringDisplay, Wait);
selection!(MenuResult: Missing, Displayed);
selection!(PopupResult: Cancelled, Left, Right);
choice!(ReservationStatus: Acquired, Pending);
editable!(User:
    name, location, password, data_phone, home_phone, last_time, last_date, attribute, flags,
    net_credit, account_credit, pending, messages, last_read, security, calls, uploads, downloads, upload_kb,
    download_kb, today_kb, minutes_used, screen_length, calls_since_password_change, attrib2,
    group, netmail_entered, echomail_entered, login_time, login_date, login_security, number,
    read_through, pages, download_limit_kb, created_at, login_password, wants_chat, ansi,
    minutes_deducted, menu_stack, menu_depth, alias, comment, first_call, combined_record,
    birthday, subscription_expiry_date, screen_width, language, date_format, forward_to,
    error_free, emsi_session, emsi_terminal, emsi_protocols, emsi_capabilities, emsi_requests,
    emsi_software, hold_attr1, hold_attr2, hold_len, chat_reason, call_sign, message_area,
    file_area, protocol, file_group, last_birthday_check, sex, xi_record, message_group, avatar,
    organization, address, password_crc, login_password_crc, last_cost_menu, menu_cost, rip,
    rip_version, attrib3, expert
);
editable!(SystemInfo:
    name, sysop, calls, last_caller, start_date, busy_per_hour, busy_per_day, sysop_next,
    last_handle, event_status, event_start_time, event_error_level, event_days, event_force,
    event_last_run, node
);
snapshot!(Terminal: columns, rows, ansi, avatar, rip, rip_version, eight_bit, encoding);
snapshot!(DropFileInfo: format, extended, remote_access);
snapshot!(LineSettings: port, baud, connect_speed, carrier_detection);
record!(SerialOptions:
    address, irq, flow, receive_buffer, transmit_buffer, fifo_trigger, disable_fifo,
    disable_fossil
);
snapshot!(Communications: method, serial, uses_socket, handle, disable_dtr_command);
snapshot!(ProgramInfo: name, version, copyright);
record!(LegacySettings:
    registration_name, registration_key, no_copyright, max_key_latency, swapping_disabled,
    no_ems, swap_path
);
record!(WindowOptions: show, icon);
snapshot!(LaunchSettings: drop_file, log_file, max_time, force_local, silent);
record!(Graphics: ansi, avatar, rip);
record!(ExitLevels:
    critical, carrier_lost, hangup, time_expired, inactivity, return_to_bbs, normal
);
record!(ExitPolicy: levels, terminate_on_automatic_exit);
record!(Shutdown: code, hangup);
record!(Paging: policy, start_minute, end_minute, beep, status);
record!(SessionPolicy:
    page, caller_keyboard, inactivity_suspended, clear_on_exit, always_clear, rip_window,
    full_color, full_updates, status_enabled, diagnostics
);
record!(ColorMarkup: delimiter, attribute_prefix);
record!(ListingColors: title, name, size, offline, comment);
editable!(FileDisplay:
    page_pausing, allow_pause, allow_stop, remote_access_codes, simulate_modem, colors
);
record!(FieldOptions:
    row, column, normal, highlight, blank, no_redraw, field_mode, strict, password,
    allow_cancel, require_full, auto_enter, auto_delete, keep_blank, fixed_literals,
    leave_blank, show_size
);
record!(MultilineOptions: area, format, capacity, grow);
snapshot!(EditedField: action, bytes);
snapshot!(EditedText: bytes, capacity);
record!(OperatorKey: scan, ascii);
record!(OperatorKeys:
    chat, shell, return_to_bbs, hangup, keyboard_toggle, less_time, lockout, more_time, status,
    sysop_next
);
record!(CustomLogin: name, location, security, minutes, graphics, baud);
record!(PageKeys: yes, no, nonstop);
record!(Border: upper_left, top, upper_right, left, lower_left, lower_right, bottom, right);
record!(DisplayStyle:
    border, chat_operator, chat_caller, page_prompt, local_window, menu_title, menu_border,
    menu_text, menu_hotkey, menu_selected, menu_selected_hotkey
);
record!(WindowStyle: border, title, interior);
record!(BitmapMode: width, height, colors, aspect_ratio);
snapshot!(MouseButtons: left, middle, right, x1, x2);
