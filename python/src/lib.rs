//! Python owns a token. Only the thread that initialized the Rust Door
//! can borrow it, including when Python releases the interpreter lock.
use opendoors::{Connection, Destination, Inactivity, InputSource, Key, Rect, TimeRemaining};
use opendoors::{Door, Encoding, EncodingErrors, Error, Result};
use opendoors::{Notification, SuppressedDoor, TelnetBinary};
use pyo3::types::PyBytes;
use pyo3::{create_exception, exceptions::*, prelude::*};
use std::time::Duration;
use std::{
    cell::RefCell,
    path::PathBuf,
    thread::{self, ThreadId},
};

create_exception!(opendoors, DoorError, PyException);
create_exception!(opendoors, OwnershipError, DoorError);
create_exception!(opendoors, InitializationError, DoorError);
create_exception!(opendoors, SessionEnded, DoorError);
create_exception!(opendoors, Disconnected, SessionEnded);
create_exception!(opendoors, TimeExpired, SessionEnded);
create_exception!(opendoors, Unsupported, DoorError);
create_exception!(opendoors, NativeError, DoorError);

fn translate(e: Error) -> PyErr {
    let message = e.to_string();
    match e {
        Error::AlreadyInitialized => OwnershipError::new_err(message),
        Error::Initialization => InitializationError::new_err(message),
        Error::SessionEnded => SessionEnded::new_err(message),
        Error::TimeExpired => TimeExpired::new_err(message),
        Error::Disconnected => Disconnected::new_err(message),
        Error::NoAnsi | Error::Unsupported(_) => Unsupported::new_err(message),
        Error::Timeout => PyTimeoutError::new_err(message),
        Error::InvalidParameter(_) => PyValueError::new_err(message),
        Error::Encoding => PyUnicodeError::new_err(message),
        Error::Io(source) => source.into(),
        Error::Native { operation, code } => NativeError::new_err((operation, code)),
        _ => DoorError::new_err(message),
    }
}

enum Owner {
    Active(Door),
    Quiet(SuppressedDoor),
}
impl Owner {
    fn door(&mut self) -> &mut Door {
        match self {
            Self::Active(d) => d,
            Self::Quiet(s) => s.door(),
        }
    }
}
type Notice = (&'static str, Option<String>, Option<usize>);
type Progress = (usize, Option<Py<PyBaseException>>);

thread_local! {
    static OWNER: RefCell<Option<Owner>> = const { RefCell::new(None) };
}

#[pyclass(frozen, module = "opendoors._native")]
struct Session {
    thread: ThreadId,
    pid: u32,
}

fn busy() -> PyErr {
    OwnershipError::new_err("session is busy, closed or owned by another thread")
}

impl Session {
    fn access<R>(&self, f: impl FnOnce(&mut Option<Owner>) -> PyResult<R>) -> PyResult<R> {
        if self.pid != std::process::id() || self.thread != thread::current().id() {
            return Err(busy());
        }
        OWNER
            .try_with(|slot| {
                let mut guard = slot.try_borrow_mut().map_err(|_| busy())?;
                f(&mut guard)
            })
            .map_err(|_| busy())?
    }

    fn call<R: Send>(
        &self,
        py: Python<'_>,
        f: impl FnOnce(&mut Door) -> Result<R> + Send,
    ) -> PyResult<R> {
        py.detach(|| {
            self.access(|slot| f(slot.as_mut().ok_or_else(busy)?.door()).map_err(translate))
        })
    }
}

#[pyclass(frozen, module = "opendoors._native")]
struct SavedScreen(opendoors::SavedScreen);

fn destination(value: &str) -> PyResult<Destination> {
    match value {
        "local" => Ok(Destination::Local),
        "remote" => Ok(Destination::Remote),
        "both" => Ok(Destination::Both),
        _ => Err(PyValueError::new_err("invalid destination")),
    }
}
type Event = (bool, String, Option<char>, Option<u8>);
type Caller = (String, String, String, u16, Vec<u8>, Option<Vec<u8>>);

#[pymethods]
impl Session {
    #[new]
    #[allow(clippy::too_many_arguments)]
    #[pyo3(signature=(name, version, args, replace, utf8, log, registry, notifications))]
    fn new(
        py: Python<'_>,
        name: String,
        version: String,
        args: Vec<std::ffi::OsString>,
        replace: bool,
        utf8: Option<bool>,
        log: Option<PathBuf>,
        registry: Option<PathBuf>,
        notifications: bool,
    ) -> PyResult<Self> {
        let mut b = Door::builder()
            .program(name, version)
            .args(args)
            .map_err(translate)?;
        if replace {
            b = b.encoding_errors(EncodingErrors::Replace);
        }
        if let Some(utf8) = utf8 {
            b = b.encoding(if utf8 {
                Encoding::Utf8
            } else {
                Encoding::Cp437
            });
        }
        if let Some(path) = log {
            b = b.log_file(path);
        }
        if let Some(path) = registry {
            b = b.registry(path);
        }
        if notifications {
            b = b.notifications();
        }
        let token = Self {
            thread: thread::current().id(),
            pid: std::process::id(),
        };
        py.detach(|| {
            token.access(|slot| {
                *slot = Some(Owner::Active(b.init().map_err(translate)?));
                Ok(())
            })
        })?;
        Ok(token)
    }

    fn close(&self, py: Python<'_>, hangup: bool) -> PyResult<()> {
        py.detach(|| {
            self.access(|s| {
                if !matches!(s, Some(Owner::Active(_))) {
                    return Err(busy());
                }
                let Some(Owner::Active(door)) = s.take() else {
                    return Err(busy());
                };
                if hangup { door.hangup() } else { door.finish() }.map_err(translate)
            })
        })
    }

    fn poll(&self, py: Python<'_>) -> PyResult<()> {
        self.call(py, Door::poll)
    }

    fn display(&self, py: Python<'_>, text: String) -> PyResult<()> {
        self.call(py, |d| d.print(text))
    }

    fn user(&self, py: Python<'_>) -> PyResult<Caller> {
        let u = self.call(py, Door::user)?;
        let bytes = u.name_bytes().to_vec();
        Ok((
            u.name,
            u.alias,
            u.location,
            u.security,
            bytes,
            u.id.map(|x| x.as_bytes().to_vec()),
        ))
    }

    fn system(&self, py: Python<'_>) -> PyResult<(String, String, u16)> {
        let s = self.call(py, Door::system)?;
        Ok((s.name, s.sysop, s.node))
    }

    fn terminal(&self, py: Python<'_>) -> PyResult<(u16, u16, bool, bool, bool)> {
        let t = self.call(py, Door::terminal)?;
        Ok((
            t.columns,
            t.rows,
            t.ansi,
            t.rip,
            t.encoding == Encoding::Utf8,
        ))
    }

    fn connection(&self, py: Python<'_>) -> PyResult<&'static str> {
        match self.call(py, Door::connection)? {
            Connection::Local => Ok("local"),
            Connection::Connected => Ok("connected"),
            Connection::Disconnected => Ok("disconnected"),
            _ => Err(Unsupported::new_err("unknown connection")),
        }
    }

    fn remaining(&self, py: Python<'_>) -> PyResult<Option<u64>> {
        match self.call(py, Door::time_remaining)? {
            TimeRemaining::Finite(time) => Ok(Some(time.as_secs())),
            TimeRemaining::AtMaximum => Ok(None),
            _ => Err(Unsupported::new_err("unknown time balance")),
        }
    }

    fn set_remaining(&self, py: Python<'_>, seconds: u64) -> PyResult<()> {
        self.call(py, |d| d.set_time_remaining(Duration::from_secs(seconds)))
    }

    fn inactivity(&self, py: Python<'_>) -> PyResult<(u64, u64)> {
        let policy = self.call(py, Door::inactivity)?;
        Ok((policy.timeout.as_secs(), policy.warning.as_secs()))
    }

    fn set_inactivity(&self, py: Python<'_>, seconds: u64, warning: u64) -> PyResult<()> {
        self.call(py, |d| {
            d.set_inactivity(Inactivity::new(
                Duration::from_secs(seconds),
                Duration::from_secs(warning),
            ))
        })
    }

    fn display_bytes(
        &self,
        py: Python<'_>,
        data: Vec<u8>,
        to: &str,
        emulate: bool,
    ) -> PyResult<()> {
        let to = destination(to)?;
        self.call(py, |d| {
            if emulate {
                d.write_emulated(&data, to)
            } else {
                d.write_encoded(&data, to)
            }
        })
    }

    fn send_file(&self, py: Python<'_>, path: PathBuf) -> PyResult<()> {
        self.call(py, |d| d.send_file(path))
    }

    fn cursor(&self, py: Python<'_>) -> PyResult<(u16, u16)> {
        self.call(py, Door::cursor)
    }

    fn set_cursor(&self, py: Python<'_>, row: u16, col: u16) -> PyResult<()> {
        self.call(py, |d| d.set_cursor(row, col))
    }

    fn cell(&self, py: Python<'_>, row: u16, col: u16) -> PyResult<(char, u8)> {
        let cell = self.call(py, |d| d.cell(row, col))?;
        Ok((cell.character, cell.attribute))
    }

    fn set_attribute(&self, py: Python<'_>, attr: u8) -> PyResult<()> {
        self.call(py, |d| d.set_attribute(attr))
    }

    fn clear_screen(&self, py: Python<'_>) -> PyResult<()> {
        self.call(py, Door::clear_screen)
    }

    fn clear_line(&self, py: Python<'_>) -> PyResult<()> {
        self.call(py, Door::clear_line)
    }

    fn draw_box(&self, py: Python<'_>, rect: (u16, u16, u16, u16)) -> PyResult<()> {
        self.call(py, |d| {
            d.draw_box(Rect::new(rect.0, rect.1, rect.2, rect.3))
        })
    }

    fn scroll(&self, py: Python<'_>, rect: (u16, u16, u16, u16), distance: i16) -> PyResult<()> {
        self.call(py, |d| {
            d.scroll(Rect::new(rect.0, rect.1, rect.2, rect.3), distance)
        })
    }

    fn save_screen(&self, py: Python<'_>) -> PyResult<SavedScreen> {
        self.call(py, Door::save_screen).map(SavedScreen)
    }

    fn restore_screen(&self, py: Python<'_>, screen: &SavedScreen) -> PyResult<()> {
        self.call(py, |d| d.restore_screen(&screen.0))
    }

    fn reset_inactivity(&self, py: Python<'_>) -> PyResult<()> {
        self.call(py, Door::reset_inactivity)
    }

    fn clear_input(&self, py: Python<'_>) -> PyResult<()> {
        self.call(py, Door::clear_input)
    }

    fn key_pending(&self, py: Python<'_>) -> PyResult<bool> {
        self.call(py, Door::key_pending)
    }

    fn sleep(&self, py: Python<'_>, ms: u64) -> PyResult<()> {
        self.call(py, |d| d.sleep(Duration::from_millis(ms)))
    }

    fn event(&self, py: Python<'_>, ms: u64) -> PyResult<Option<Event>> {
        let Some(e) = self.call(py, |d| d.read_event_timeout(Duration::from_millis(ms)))? else {
            return Ok(None);
        };
        let remote = match e.source {
            InputSource::Remote => true,
            InputSource::Local => false,
            _ => return Err(Unsupported::new_err("unknown input source")),
        };
        let (kind, ch, num) = match e.key {
            Key::Char(c) => ("char", Some(c), None),
            Key::Function(n) => ("function", None, Some(n)),
            Key::Extended(n) => ("extended", None, Some(n)),
            Key::Up => ("up", None, None),
            Key::Down => ("down", None, None),
            Key::Left => ("left", None, None),
            Key::Right => ("right", None, None),
            Key::Home => ("home", None, None),
            Key::End => ("end", None, None),
            Key::PageUp => ("page_up", None, None),
            Key::PageDown => ("page_down", None, None),
            Key::Insert => ("insert", None, None),
            Key::Delete => ("delete", None, None),
            Key::ShiftTab => ("shift_tab", None, None),
            _ => return Err(Unsupported::new_err("unknown key")),
        };
        Ok(Some((remote, kind.into(), ch, num)))
    }

    fn log(&self, py: Python<'_>, text: String) -> PyResult<()> {
        self.call(py, |d| d.log(&text))
    }

    fn menu(&self, py: Python<'_>, path: PathBuf, choices: String) -> PyResult<Option<char>> {
        self.call(py, |d| d.menu(path, &choices))
    }

    fn page_sysop(&self, py: Python<'_>) -> PyResult<()> {
        self.call(py, Door::page_sysop)
    }

    fn drain(&self, py: Python<'_>) -> PyResult<Vec<Notice>> {
        self.call(py, |d| Ok(d.drain_notifications()))?
            .into_iter()
            .map(|event| {
                Ok(match event {
                    Notification::ChatStarted => ("chat_started", None, None),
                    Notification::ChatEnded => ("chat_ended", None, None),
                    Notification::TimeMessage(msg) => ("time_message", Some(msg), None),
                    Notification::Disconnected => ("disconnected", None, None),
                    Notification::SessionEnding => ("session_ending", None, None),
                    Notification::Overflow(n) => ("overflow", None, Some(n)),
                    _ => return Err(Unsupported::new_err("unknown notification")),
                })
            })
            .collect()
    }

    fn reserve(&self, py: Python<'_>, name: String, ms: u64, work: Py<PyAny>) -> PyResult<()> {
        // The callable captures its own return value and exception in Python.
        // Run it only after acquisition, never in a native callback.
        let mut result = Ok(());
        self.call(py, |d| {
            d.with_reservation(&name, Duration::from_millis(ms), || {
                result = Python::attach(|py| work.call0(py).map(|_| ()));
                Ok(())
            })
        })?;
        result
    }

    fn suppress(&self, py: Python<'_>, enabled: bool) -> PyResult<()> {
        py.detach(|| {
            self.access(|slot| {
                let (owner, result) = match (slot.take().ok_or_else(busy)?, enabled) {
                    (Owner::Active(d), true) => match d.suppress_unsolicited_output() {
                        Ok(s) => (Owner::Quiet(s), Ok(())),
                        Err((d, e)) => (Owner::Active(d), Err(translate(e))),
                    },
                    (Owner::Quiet(s), false) => {
                        let (d, r) = s.restore();
                        (Owner::Active(d), r.map_err(translate))
                    }
                    (other, _) => (other, Err(busy())),
                };
                *slot = Some(owner);
                result
            })
        })
    }

    fn telnet(&self, py: Python<'_>) -> PyResult<Option<(&'static str, bool)>> {
        Ok(self.call(py, Door::telnet_binary)?.map(|t| {
            (
                match t.mode {
                    TelnetBinary::None => "none",
                    TelnetBinary::Receive => "rx",
                    TelnetBinary::Transmit => "tx",
                    TelnetBinary::Both => "both",
                },
                t.reported,
            )
        }))
    }

    fn read_raw<'py>(
        &self,
        py: Python<'py>,
        size: usize,
        ms: u64,
    ) -> PyResult<Bound<'py, PyBytes>> {
        let mut data = vec![0; size.min(65536)];
        let count = self.call(py, |d| {
            d.read_raw(&mut data, Some(Duration::from_millis(ms)))
        })?;
        Ok(PyBytes::new(py, &data[..count]))
    }

    fn write_raw(&self, py: Python<'_>, data: Vec<u8>, ms: u64) -> PyResult<Progress> {
        let (accepted, error) = self.call(py, |d| {
            Ok(
                match d.write_raw(&data, Destination::Remote, Some(Duration::from_millis(ms))) {
                    Ok(()) => (data.len(), None),
                    Err(e) => (e.accepted, Some(e.error)),
                },
            )
        })?;
        Ok((accepted, error.map(|e| translate(e).into_value(py))))
    }
}

#[pymodule]
fn _native(m: &Bound<'_, PyModule>) -> PyResult<()> {
    m.add_class::<Session>()?;
    m.add_class::<SavedScreen>()?;
    macro_rules! errors {
        ($($name:ident),*) => { $(m.add(stringify!($name),m.py().get_type::<$name>())?;)* };
    }
    errors!(
        DoorError,
        OwnershipError,
        InitializationError,
        SessionEnded,
        Disconnected,
        TimeExpired,
        Unsupported,
        NativeError
    );
    Ok(())
}
