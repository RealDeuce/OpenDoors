//! Python owns a token. Only the thread that initialized the Rust Door
//! can borrow it, including when Python releases the interpreter lock.
mod callbacks;
mod startup;
mod values;
mod worker;
use callbacks::{ChatControl, Errors, PersonalityContext, EDITOR};
use opendoors::{self as od, binding::Session as Owner};
use opendoors::{Connection, Destination, Inactivity, InputSource, Key, Rect, TimeRemaining};
use opendoors::{Door, Encoding, EncodingErrors, Error, Result};
use opendoors::{Notification, TelnetBinary};
use pyo3::types::PyBytes;
use pyo3::types::PyDict;
use pyo3::{create_exception, exceptions::*, prelude::*};
use std::ffi::OsString;
use std::time::Duration;
use std::{
    cell::RefCell,
    path::PathBuf,
    thread::{self, ThreadId},
};
use values::*;

create_exception!(opendoors, InvalidInput, PyValueError);
create_exception!(opendoors, DoorError, PyException);
create_exception!(opendoors, OwnershipError, DoorError);
create_exception!(opendoors, InitializationError, DoorError);
create_exception!(opendoors, SessionEnded, DoorError);
create_exception!(opendoors, Disconnected, SessionEnded);
create_exception!(opendoors, TimeExpired, SessionEnded);
create_exception!(opendoors, Unsupported, DoorError);
create_exception!(opendoors, NativeError, DoorError);

create_exception!(opendoors, SectionNotFound, DoorError);

fn translate(e: Error) -> PyErr {
    let message = e.to_string();
    match e {
        Error::DropFile {
            kind,
            detail,
            path,
            source,
        } => Python::attach(|py| {
            match class(py, "DropFileError").and_then(|class| {
                class.call1((
                    format!("{kind:?}"),
                    detail,
                    path,
                    source.and_then(|e| e.raw_os_error()),
                ))
            }) {
                Ok(value) => PyErr::from_value(value),
                Err(problem) => problem,
            }
        }),
        Error::FileLock { source, path, .. } => {
            let code = source.raw_os_error().unwrap_or_default();
            let path = path.into_os_string();
            #[cfg(windows)]
            return PyOSError::new_err((0, message, path, code));
            #[cfg(unix)]
            PyOSError::new_err((code, message, path))
        }
        Error::AlreadyInitialized => OwnershipError::new_err(message),
        Error::Initialization => InitializationError::new_err(message),
        Error::SessionEnded => SessionEnded::new_err(message),
        Error::TimeExpired => TimeExpired::new_err(message),
        Error::Disconnected => Disconnected::new_err(message),
        Error::NoAnsi | Error::Unsupported(_) => Unsupported::new_err(message),
        Error::SectionNotFound => SectionNotFound::new_err(message),
        Error::InvalidInput => InvalidInput::new_err(message),
        Error::Timeout => PyTimeoutError::new_err(message),
        Error::InvalidParameter(_) => PyValueError::new_err(message),
        Error::Encoding => PyUnicodeError::new_err(message),
        Error::Io(source) => source.into(),
        Error::Native { operation, code } => NativeError::new_err((operation, code)),
        _ => DoorError::new_err(message),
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
    errors: Errors,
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
        if self.pid != std::process::id() || self.thread != thread::current().id() {
            return Err(busy());
        }
        py.detach(|| {
            EDITOR.with(|slot| {
                if slot.available() {
                    slot.call(f)
                } else {
                    self.access(|slot| f(slot.as_mut().ok_or_else(busy)?.door()).map_err(translate))
                }
            })
        })
    }
    fn scope<R: Send>(
        &self,
        py: Python<'_>,
        f: impl FnOnce(&mut Owner) -> Result<R> + Send,
    ) -> PyResult<R> {
        py.detach(|| self.access(|slot| f(slot.as_mut().ok_or_else(busy)?).map_err(translate)))
    }
}

#[pyclass(module = "opendoors._native", frozen)]
struct SavedCaller(od::DropRecord);

#[pymethods]
impl SavedCaller {
    #[new]
    fn new(
        py: Python<'_>,
        path: PathBuf,
        mode: &str,
        formats: Vec<Value<'_>>,
        allow_blank_account: bool,
    ) -> PyResult<Self> {
        let order = formats
            .iter()
            .map(od::DropFileFormat::read)
            .collect::<PyResult<Vec<_>>>()?;
        let options = od::DropOptions::default().allow_blank_account(allow_blank_account);
        match py.detach(|| match (mode, order.as_slice()) {
            ("detect", [format]) => options.detect(path, Some(*format)),
            ("read", [format]) => options.read(path, *format),
            ("find", _) => options.find(path, &order),
            _ => Err(Error::InvalidParameter("inspection mode")),
        }) {
            Ok(record) => Ok(Self(record)),
            Err(e) => Err(translate(e)),
        }
    }

    fn transport(&self) -> (&str, Option<usize>, Option<u32>) {
        let method = if self.0.transport() == od::DropTransport::Unknown {
            ""
        } else {
            &self.0.connection
        };
        (method, self.0.handle(), self.0.baud_rate())
    }

    fn source(&self, py: Python<'_>) -> PyResult<Object> {
        let s = self.0.source().map_err(translate)?;
        let values = PyDict::new(py);
        values.set_item("format", s.format.object(py)?)?;
        values.set_item("encoding", s.encoding.object(py)?)?;
        values.set_item("path", s.path)?;
        values.set_item("name", s.name)?;
        values.set_item("alias", s.alias)?;
        values.set_item("id", s.id)?;
        values.set_item("number", s.number)?;
        values.set_item("node", s.node)?;
        values.set_item("connection", s.connection)?;
        values.set_item("endpoint", s.endpoint)?;
        values.set_item("minutes", s.minutes)?;
        values.set_item("seconds", s.seconds)?;
        values.set_item("deadline", s.deadline)?;
        values.set_item("baud", s.baud)?;
        values.set_item("locked_baud", s.locked_baud)?;
        values.set_item("port", s.port)?;
        values.set_item("security", s.security)?;
        values.set_item("columns", s.columns)?;
        values.set_item("rows", s.rows)?;
        values.set_item("bbs_name", s.bbs_name)?;
        values.set_item("location", s.location)?;
        values.set_item("ansi", s.ansi)?;
        values.set_item("avatar", s.avatar)?;
        values.set_item("rip", s.rip)?;
        values.set_item("local_display", s.local_display)?;
        Ok(class(py, "DropSource")?.call((), Some(&values))?.unbind())
    }

    fn fields(&self, py: Python<'_>) -> PyResult<Object> {
        let r = &self.0;
        Ok((
            r.path.clone(),
            r.format.object(py)?,
            r.encoding.object(py)?,
            &r.name,
            &r.alias,
            PyBytes::new(py, &r.name_bytes),
            PyBytes::new(py, &r.alias_bytes),
            &r.id,
            &r.number,
            &r.node,
            &r.connection,
            &r.endpoint,
        )
            .into_pyobject(py)?
            .into_any()
            .unbind())
    }
}

#[pyclass(module = "opendoors._native")]
struct Canvas(std::sync::Mutex<Option<od::Canvas>>);

impl Canvas {
    fn active(&mut self) -> PyResult<&mut od::Canvas> {
        self.0
            .get_mut()
            .unwrap_or_else(|e| e.into_inner())
            .as_mut()
            .ok_or_else(|| PyValueError::new_err("closed canvas"))
    }
}
fn canvas_caps(caps: od::CanvasCapabilities) -> (bool, bool, bool, bool) {
    (caps.unicode, caps.indexed, caps.wide, caps.bmp_only)
}
fn canvas_mode((utf8, indexed, wide): (bool, bool, bool)) -> od::CanvasMode {
    od::CanvasMode {
        utf8,
        indexed,
        wide,
    }
}
#[pymethods]
impl Canvas {
    #[new]
    fn new(columns: u16, rows: u16) -> PyResult<Self> {
        Ok(Self(std::sync::Mutex::new(Some(
            od::Canvas::new(columns, rows).map_err(translate)?,
        ))))
    }
    fn put(&mut self, column: u16, row: u16, cell: (char, u8, u8, u8, u8)) -> PyResult<()> {
        let (character, width, attribute, foreground, background) = cell;
        self.active()?
            .put(
                column,
                row,
                od::Glyph {
                    character,
                    width,
                    attribute,
                    foreground,
                    background,
                },
            )
            .map_err(translate)
    }
    fn invalidate(&mut self, target: &str) -> PyResult<()> {
        self.active()?
            .invalidate(destination(target)?)
            .map_err(translate)
    }
    fn close(&mut self) {
        self.0.get_mut().unwrap_or_else(|e| e.into_inner()).take();
    }
}

#[pyclass(module = "opendoors._native")]
struct LocalTerminal(std::sync::Mutex<Option<od::LocalTerminal>>);

type ConsoleKey = (&'static str, Option<char>, Option<u8>);

#[pymethods]
impl LocalTerminal {
    #[new]
    fn new() -> PyResult<Self> {
        Ok(Self(std::sync::Mutex::new(Some(
            od::LocalTerminal::open().map_err(translate)?,
        ))))
    }
    fn canvas_capabilities(
        &mut self,
        frame: &mut Canvas,
        mode: (bool, bool, bool),
    ) -> PyResult<(bool, bool, bool, bool)> {
        self.0
            .get_mut()
            .unwrap_or_else(|e| e.into_inner())
            .as_mut()
            .ok_or_else(|| PyValueError::new_err("closed terminal"))?
            .canvas_capabilities(frame.active()?, canvas_mode(mode))
            .map(canvas_caps)
            .map_err(translate)
    }
    fn present(
        &mut self,
        frame: &mut Canvas,
        mode: (bool, bool, bool),
        origin: (u16, u16),
    ) -> PyResult<()> {
        self.0
            .get_mut()
            .unwrap_or_else(|e| e.into_inner())
            .as_mut()
            .ok_or_else(|| PyValueError::new_err("closed terminal"))?
            .present_at(frame.active()?, canvas_mode(mode), origin)
            .map_err(translate)
    }
    fn size(&mut self) -> PyResult<(u16, u16)> {
        self.0
            .get_mut()
            .unwrap_or_else(|e| e.into_inner())
            .as_ref()
            .ok_or_else(|| PyValueError::new_err("closed terminal"))?
            .size()
            .map_err(translate)
    }
    fn poll(&mut self) -> PyResult<Option<ConsoleKey>> {
        self.0
            .get_mut()
            .unwrap_or_else(|e| e.into_inner())
            .as_mut()
            .ok_or_else(|| PyValueError::new_err("closed terminal"))?
            .poll()
            .map_err(translate)?
            .map(key)
            .transpose()
    }
    fn close(&mut self) -> PyResult<()> {
        if let Some(t) = self.0.get_mut().unwrap_or_else(|e| e.into_inner()).take() {
            t.close().map_err(translate)?;
        }
        Ok(())
    }
}

#[pyclass(module = "opendoors._native")]
struct FileLock(std::sync::Mutex<Option<od::FileLock>>);

fn lock_options(shared: bool, native: bool) -> (od::LockMode, od::LockStrategy) {
    let mode = if shared {
        od::LockMode::Shared
    } else {
        od::LockMode::Exclusive
    };
    let strategy = if native {
        od::LockStrategy::Native
    } else {
        od::LockStrategy::Portable
    };
    (mode, strategy)
}

#[pymethods]
impl FileLock {
    #[staticmethod]
    fn try_acquire(
        py: Python<'_>,
        path: PathBuf,
        shared: bool,
        native: bool,
    ) -> PyResult<Option<Self>> {
        let (mode, strategy) = lock_options(shared, native);
        py.detach(move || od::FileLock::try_acquire_with(path, mode, strategy))
            .map(|lock| lock.map(|ticket| Self(std::sync::Mutex::new(Some(ticket)))))
            .map_err(translate)
    }

    #[new]
    #[pyo3(signature = (path, shared, timeout, native))]
    fn new(
        py: Python<'_>,
        path: PathBuf,
        shared: bool,
        timeout: Option<Duration>,
        native: bool,
    ) -> PyResult<Self> {
        let (mode, strategy) = lock_options(shared, native);
        py.detach(move || od::FileLock::acquire_with(path, mode, timeout, strategy))
            .map(|ticket| Self(std::sync::Mutex::new(Some(ticket))))
            .map_err(translate)
    }

    fn close(&mut self) -> PyResult<()> {
        if let Some(ticket) = self.0.get_mut().unwrap_or_else(|e| e.into_inner()).take() {
            ticket.release().map_err(translate)?;
        }
        Ok(())
    }
}

#[pyclass(frozen, module = "opendoors")]
struct LocalScreen(od::LocalScreen);

fn cells(values: &Value<'_>) -> PyResult<Vec<od::Cell>> {
    values.try_iter()?.map(|x| od::Cell::read(&x?)).collect()
}
fn read_options(
    display: (bool, bool, bool, u8, u32, bool, bool),
    deadline: Option<Duration>,
) -> od::ReadOptions {
    let mut options = od::ReadOptions::default();
    let (echo, newline, no_edit, mask, cancel, local, remote) = display;
    options.echo = echo;
    options.newline = newline;
    options.no_edit = no_edit;
    options.mask = mask;
    options.cancel = cancel;
    options.deadline = deadline;
    od::binding::after_cr(options, local, remote)
}
fn wait(timeout: Option<Duration>, until: Option<Duration>) -> od::InputWait {
    use od::InputWait::*;
    match (timeout, until) {
        (_, Some(d)) => Until(d),
        (None, None) => Forever,
        (Some(Duration::ZERO), _) => Poll,
        (Some(d), _) => Timeout(d),
    }
}
fn source(py: Python<'_>, src: InputSource) -> PyResult<Object> {
    let name = match src {
        InputSource::Local => "LOCAL",
        InputSource::Remote => "REMOTE",
        _ => return Err(invalid("source")),
    };
    Ok(class(py, "InputSource")?.getattr(name)?.unbind())
}
fn byte_key(py: Python<'_>, k: od::ByteKey) -> PyResult<Object> {
    match k {
        od::ByteKey::Byte(n) => n.object(py),
        od::ByteKey::Extended(k) => {
            let (kind, ch, num) = key(k)?;
            Ok(class(py, "Key")?
                .call1((class(py, "KeyKind")?.call1((kind,))?, ch, num))?
                .unbind())
        }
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
fn key(key: Key) -> PyResult<(&'static str, Option<char>, Option<u8>)> {
    Ok(match key {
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
    })
}

#[pymethods]
impl Session {
    #[new]
    #[allow(clippy::too_many_arguments)]
    #[pyo3(signature=(name, version, args, replace, utf8, log, registry, notifications, options, defaults, record=None))]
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
        options: Py<PyDict>,
        defaults: startup::Defaults,
        record: Option<&SavedCaller>,
    ) -> PyResult<Self> {
        let inspected = record.map(|r| r.0.clone());
        let token = Self {
            thread: thread::current().id(),
            pid: std::process::id(),
            errors: Errors::default(),
        };
        py.detach(|| {
            token.access(|slot| {
                if slot.is_some() {
                    return Err(busy());
                }
                // Build here. Native hooks are owned by this thread and the
                // configured DoorBuilder cannot cross the detach boundary.
                let mut b = startup::defaults(Door::builder().program(name, version), defaults)?
                    .args(args)
                    .map_err(translate)?;
                if replace {
                    b = b.encoding_errors(EncodingErrors::Replace)
                }
                if let Some(utf8) = utf8 {
                    b = b.encoding(if utf8 {
                        Encoding::Utf8
                    } else {
                        Encoding::Cp437
                    })
                }
                if let Some(p) = log {
                    b = b.log_file(p)
                }
                if let Some(p) = registry {
                    b = b.registry(p)
                }
                if notifications {
                    b = b.notifications()
                }
                let b =
                    Python::attach(|py| startup::configure(b, options.bind(py), &token.errors))?;
                let b = match inspected {
                    Some(record) => b.drop_record(record),
                    None => b,
                };
                let result = b.init().map_err(translate);
                token.errors.take()?;
                *slot = Some(Owner::new(result?));
                Ok(())
            })
        })?;
        Ok(token)
    }
    fn close(&self, py: Python<'_>, hangup: bool, code: i32) -> PyResult<Vec<Py<PyBaseException>>> {
        let errors = py.detach(|| {
            self.access(|s| {
                if !s.as_ref().is_some_and(Owner::is_empty) {
                    return Err(busy());
                }
                let door = s.take().ok_or_else(busy)?.finish();
                let result = door
                    .shutdown(od::Shutdown { code, hangup })
                    .map_err(translate);
                // Once shutdown has consumed the session, even an OwnershipError
                // raised by a hook must leave the Python door closed.
                Ok([self.errors.take().err(), result.err()])
            })
        })?;
        Ok(errors
            .into_iter()
            .flatten()
            .map(|e| e.into_value(py))
            .collect())
    }

    #[staticmethod]
    fn notify_hangup() -> PyResult<()> {
        #[cfg(unix)]
        {
            Door::notify_hangup();
            Ok(())
        }
        #[cfg(not(unix))]
        Err(Unsupported::new_err("SIGHUP requires Unix"))
    }

    fn set_door_time_limit(&self, py: Python<'_>, seconds: u32, warning: u32) -> PyResult<()> {
        self.call(py, |d| {
            d.set_door_time_limit(
                Duration::from_secs(seconds.into()),
                Duration::from_secs(warning.into()),
            )
        })
    }
    fn set_door_deadline(&self, py: Python<'_>, ms: u64, warning: u32) -> PyResult<()> {
        self.call(py, |d| {
            d.set_door_deadline(
                Duration::from_millis(ms),
                Duration::from_secs(warning.into()),
            )
        })
    }
    fn clear_door_deadline(&self, py: Python<'_>) -> PyResult<()> {
        self.call(py, Door::clear_door_deadline)
    }
    #[pyo3(signature=(warning,expiry))]
    fn set_door_messages(
        &self,
        py: Python<'_>,
        warning: Option<String>,
        expiry: Option<String>,
    ) -> PyResult<()> {
        self.call(py, |d| {
            d.set_door_messages(warning.as_deref(), expiry.as_deref())
        })
    }
    fn launch_info(&self, py: Python<'_>) -> PyResult<(String, bool, String, String, bool)> {
        let info = self.call(py, Door::launch_info)?;
        Ok((
            format!("{:?}", info.format),
            info.local,
            info.source_id,
            info.source_number,
            info.has_source_key,
        ))
    }

    fn sample_time(&self, py: Python<'_>) -> PyResult<(u64, u8, Duration)> {
        let (budget, at) = self.call(py, Door::sample_time)?;
        Ok((budget.remaining.as_secs(), budget.source as u8, at))
    }

    fn effective_time(&self, py: Python<'_>) -> PyResult<(u64, u8)> {
        let budget = self.call(py, Door::effective_time)?;
        Ok((budget.remaining.as_secs(), budget.source as u8))
    }
    fn set_silent(&self, py: Python<'_>, silent: bool) -> PyResult<()> {
        self.call(py, |d| d.set_silent(silent))
    }

    fn poll(&self, py: Python<'_>) -> PyResult<()> {
        self.call(py, Door::poll)
    }

    fn finish_page(&self, py: Python<'_>, after_cr: bool) -> PyResult<()> {
        let mut page = od::Pager {
            after_cr,
            ..Default::default()
        };
        self.call(py, |d| d.finish_page(&mut page))
    }

    fn page_chunk(
        &self,
        py: Python<'_>,
        state: (u16, u16, bool),
        data: &[u8],
    ) -> PyResult<(usize, u16, bool)> {
        let mut page = od::Pager {
            rows: state.0,
            lines: state.1,
            after_cr: state.2,
        };
        let n = self.call(py, |d| d.page_chunk(&mut page, data))?;
        Ok((n, page.lines, page.after_cr))
    }
    fn supports_color(&self, py: Python<'_>) -> PyResult<bool> {
        self.call(py, Door::supports_color)
    }
    fn supports_cursor(&self, py: Python<'_>) -> PyResult<bool> {
        self.call(py, Door::supports_cursor)
    }
    fn canvas_capabilities(
        &self,
        py: Python<'_>,
        frame: &mut Canvas,
        target: &str,
        mode: (bool, bool, bool),
    ) -> PyResult<(bool, bool, bool, bool)> {
        let frame = frame.active()?;
        let target = destination(target)?;
        self.call(py, |d| {
            d.canvas_capabilities(frame, target, canvas_mode(mode))
        })
        .map(canvas_caps)
    }
    fn present_canvas(
        &self,
        py: Python<'_>,
        frame: &mut Canvas,
        target: &str,
        mode: (bool, bool, bool),
        origin: (u16, u16),
    ) -> PyResult<()> {
        let frame = frame.active()?;
        let target = destination(target)?;
        self.call(py, |d| {
            d.present_at(frame, target, canvas_mode(mode), origin)
        })
    }
    fn print_batch(&self, py: Python<'_>, runs: Vec<(String, u8)>) -> PyResult<()> {
        let batch: Vec<_> = runs
            .iter()
            .map(|(text, attr)| (text.as_str(), *attr))
            .collect();
        self.call(py, |d| d.print_batch(&batch))
    }
    fn literal(&self, py: Python<'_>, text: String, attribute: u8) -> PyResult<()> {
        self.call(py, |d| d.print_literal(text, attribute))
    }
    fn display(&self, py: Python<'_>, text: String) -> PyResult<()> {
        self.call(py, |d| d.print(text))
    }

    fn user(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::user)?.object(py)
    }
    fn set_user(&self, py: Python<'_>, value: &Value<'_>) -> PyResult<()> {
        let mut new = self.call(py, Door::user)?;
        if field::<Vec<u8>>(value, "name_bytes")? != new.name_bytes()
            || field::<Option<Vec<u8>>>(value, "id")?.as_deref()
                != new.id.as_ref().map(od::UserId::as_bytes)
        {
            return Err(invalid("derived user identity"));
        }
        new.update(value)?;
        self.call(py, |d| d.edit_user(|v| *v = new))
    }
    fn system(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::system)?.object(py)
    }
    fn set_system(&self, py: Python<'_>, value: &Value<'_>) -> PyResult<()> {
        let mut new = self.call(py, Door::system)?;
        new.update(value)?;
        self.call(py, |d| d.edit_system(|v| *v = new))
    }
    fn physical_size(&self, py: Python<'_>) -> PyResult<Option<(u16, u16)>> {
        self.call(py, Door::physical_size)
    }
    fn screen_generation(&self, py: Python<'_>) -> PyResult<(u32, u32)> {
        self.call(py, Door::screen_generation)
    }
    fn geometry(&self, py: Python<'_>) -> PyResult<(u16, u16, u16, u8, u8, u8)> {
        let g = self.call(py, Door::geometry)?;
        Ok((
            g.columns,
            g.rows,
            g.page_length,
            g.column_source as u8,
            g.row_source as u8,
            g.page_source as u8,
        ))
    }
    fn terminal(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::terminal)?.object(py)
    }
    fn local_display_is_tty(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::local_display_is_tty)?.object(py)
    }
    fn line_settings(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::line_settings)?.object(py)
    }
    fn drop_file_info(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::drop_file_info)?.object(py)
    }
    fn communications(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::communications)?.object(py)
    }
    fn program_info(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::program_info)?.object(py)
    }
    fn legacy(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::legacy)?.object(py)
    }
    fn set_legacy(&self, py: Python<'_>, value: &Value<'_>) -> PyResult<()> {
        let new = od::LegacySettings::read(value)?;
        self.call(py, |d| d.set_legacy(&new))
    }
    fn window_options(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::window_options)?.object(py)
    }
    fn launch_settings(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::launch_settings)?.object(py)
    }
    fn config_file(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::config_file)?.object(py)
    }
    fn input_capacity(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::input_capacity)?.object(py)
    }
    fn session_policy(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::session_policy)?.object(py)
    }
    fn set_session_policy(&self, py: Python<'_>, value: &Value<'_>) -> PyResult<()> {
        let new = od::SessionPolicy::read(value)?;
        self.call(py, |d| d.set_session_policy(new))
    }
    fn exit_policy(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::exit_policy)?.object(py)
    }
    fn set_exit_policy(&self, py: Python<'_>, value: &Value<'_>) -> PyResult<()> {
        let new = od::ExitPolicy::read(value)?;
        self.call(py, |d| d.set_exit_policy(new))
    }
    fn withheld_time(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::withheld_time)?.object(py)
    }
    fn last_diagnostic(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::last_diagnostic)?.object(py)
    }
    fn display_style(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::display_style)?.object(py)
    }
    fn set_display_style(&self, py: Python<'_>, value: &Value<'_>) -> PyResult<()> {
        let new = od::DisplayStyle::read(value)?;
        self.call(py, |d| d.set_display_style(new))
    }
    fn attribute(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::attribute)?.object(py)
    }
    fn color_markup(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::color_markup)?.object(py)
    }
    fn set_color_markup(&self, py: Python<'_>, value: &Value<'_>) -> PyResult<()> {
        let new = od::ColorMarkup::read(value)?;
        self.call(py, |d| d.set_color_markup(new))
    }
    fn file_display(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::file_display)?.object(py)
    }
    fn set_file_display(&self, py: Python<'_>, value: &Value<'_>) -> PyResult<()> {
        let mut new = self.call(py, Door::file_display)?;
        new.update(value)?;
        self.call(py, |d| d.set_file_display(new))
    }
    fn screen_snapshot_size(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::screen_snapshot_size)?.object(py)
    }
    fn elapsed(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::elapsed)?.object(py)
    }
    fn operator_keys(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::operator_keys)?.object(py)
    }
    fn set_operator_keys(&self, py: Python<'_>, value: &Value<'_>) -> PyResult<()> {
        let new = od::OperatorKeys::read(value)?;
        self.call(py, |d| d.set_operator_keys(new))
    }
    fn last_hotkey(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::last_hotkey)?.object(py)
    }
    fn status_line(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::status_line)?.object(py)
    }
    fn set_status_line(&self, py: Python<'_>, value: &Value<'_>) -> PyResult<()> {
        let new = od::StatusLine::read(value)?;
        self.call(py, |d| d.set_status_line(new))
    }
    fn status_redraw_pending(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::status_redraw_pending)?.object(py)
    }
    fn page_keys(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::page_keys)?.object(py)
    }
    fn set_page_keys(&self, py: Python<'_>, value: &Value<'_>) -> PyResult<()> {
        let new = od::PageKeys::read(value)?;
        self.call(py, |d| d.set_page_keys(new))
    }
    fn chat_active(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::chat_active)?.object(py)
    }
    fn logging_enabled(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::logging_enabled)?.object(py)
    }
    fn set_logging_enabled(&self, py: Python<'_>, value: &Value<'_>) -> PyResult<()> {
        let new = bool::read(value)?;
        self.call(py, |d| d.set_logging_enabled(new))
    }
    fn spawn_freeze_time(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::spawn_freeze_time)?.object(py)
    }
    fn set_spawn_freeze_time(&self, py: Python<'_>, value: &Value<'_>) -> PyResult<()> {
        let new = bool::read(value)?;
        self.call(py, |d| d.set_spawn_freeze_time(new))
    }
    fn set_ansi(&self, py: Python<'_>, v: &Value<'_>) -> PyResult<()> {
        let value = bool::read(v)?;
        self.call(py, |d| d.set_ansi(value))
    }
    fn set_avatar(&self, py: Python<'_>, v: &Value<'_>) -> PyResult<()> {
        let value = bool::read(v)?;
        self.call(py, |d| d.set_avatar(value))
    }
    fn set_rip(&self, py: Python<'_>, v: &Value<'_>) -> PyResult<()> {
        let value = bool::read(v)?;
        self.call(py, |d| d.set_rip(value))
    }
    fn set_eight_bit(&self, py: Python<'_>, v: &Value<'_>) -> PyResult<()> {
        let value = bool::read(v)?;
        self.call(py, |d| d.set_eight_bit(value))
    }
    fn set_encoding(&self, py: Python<'_>, v: &Value<'_>) -> PyResult<()> {
        let value = Encoding::read(v)?;
        self.call(py, |d| d.set_encoding(value))
    }
    fn set_carrier_detection(&self, py: Python<'_>, v: &Value<'_>) -> PyResult<()> {
        let value = bool::read(v)?;
        self.call(py, |d| d.set_carrier_detection(value))
    }
    fn force_status_update(&self, py: Python<'_>) -> PyResult<()> {
        self.call(py, Door::force_status_update)
    }
    fn request_status_redraw(&self, py: Python<'_>) -> PyResult<()> {
        self.call(py, Door::request_status_redraw)
    }
    fn open_log(&self, py: Python<'_>) -> PyResult<()> {
        self.call(py, Door::open_log)
    }
    fn chat(&self, py: Python<'_>) -> PyResult<()> {
        self.call(py, Door::chat)
    }
    fn take_diagnostic(&self, py: Python<'_>) -> PyResult<Option<i16>> {
        self.call(py, Door::take_diagnostic)
    }
    fn autodetect(&self, py: Python<'_>) -> PyResult<Object> {
        self.call(py, Door::autodetect)?.object(py)
    }
    fn config_keyword(&self, py: Python<'_>, v: &Value<'_>) -> PyResult<String> {
        let a = od::ConfigKeyword::read(v)?;
        self.call(py, |d| d.config_keyword(a))
    }
    fn custom_line(&self, py: Python<'_>, v: &Value<'_>) -> PyResult<String> {
        let a = od::CustomLine::read(v)?;
        self.call(py, |d| d.custom_line(a))
    }
    fn color_name(&self, py: Python<'_>, v: &Value<'_>) -> PyResult<String> {
        let a = od::ColorWord::read(v)?;
        self.call(py, |d| d.color_name(a))
    }
    fn feature_enabled(&self, py: Python<'_>, v: &Value<'_>) -> PyResult<bool> {
        let a = od::Feature::read(v)?;
        self.call(py, |d| d.feature_enabled(a))
    }
    fn unbind_key(&self, py: Python<'_>, v: &Value<'_>) -> PyResult<bool> {
        let a = od::OperatorKey::read(v)?;
        self.call(py, |d| d.unbind_key(a))
    }
    fn prompt(&self, py: Python<'_>, v: &Value<'_>) -> PyResult<Option<String>> {
        let a = od::Prompt::read(v)?;
        self.call(py, |d| d.prompt(a))
    }
    fn suppress_prompt(&self, py: Python<'_>, v: &Value<'_>) -> PyResult<()> {
        let a = od::Prompt::read(v)?;
        self.call(py, |d| d.suppress_prompt(a))
    }
    fn set_personality(&self, py: Python<'_>, a: &str) -> PyResult<()> {
        self.call(py, |d| d.set_personality(a))
    }
    fn set_dtr(&self, py: Python<'_>, a: bool) -> PyResult<()> {
        self.call(py, |d| d.set_dtr(a))
    }
    fn set_disable_dtr_command(&self, py: Python<'_>, a: &str) -> PyResult<()> {
        self.call(py, |d| d.set_disable_dtr_command(a))
    }
    fn parse_color(&self, py: Python<'_>, a: &str) -> PyResult<u8> {
        self.call(py, |d| d.parse_color(a))
    }
    fn print_colored(&self, py: Python<'_>, a: &str) -> PyResult<()> {
        self.call(py, |d| d.print_colored(a))
    }
    fn write_colored(&self, py: Python<'_>, a: &[u8]) -> PyResult<()> {
        self.call(py, |d| d.write_colored(a))
    }
    fn list_files(&self, py: Python<'_>, a: PathBuf) -> PyResult<()> {
        self.call(py, |d| d.list_files(a))
    }
    fn run_command(&self, py: Python<'_>, a: String) -> PyResult<()> {
        self.call(py, |d| d.run_command(a))
    }
    fn set_unsolicited_output(&self, py: Python<'_>, a: bool) -> PyResult<bool> {
        self.call(py, |d| d.set_unsolicited_output(a))
    }
    fn set_feature_enabled(&self, py: Python<'_>, v: &Value<'_>, enabled: bool) -> PyResult<()> {
        let k = od::Feature::read(v)?;
        self.call(py, |d| d.set_feature_enabled(k, enabled))
    }
    fn set_prompt(&self, py: Python<'_>, v: &Value<'_>, text: &str) -> PyResult<()> {
        let k = od::Prompt::read(v)?;
        self.call(py, |d| d.set_prompt(k, text))
    }
    fn send_file_section(&self, py: Python<'_>, path: PathBuf, section: &str) -> PyResult<()> {
        self.call(py, |d| d.send_file_section(path, section))
    }
    fn check_callbacks(&self, py: Python<'_>) -> PyResult<()> {
        self.call(py, Door::check_callbacks)?;
        self.errors.take()
    }
    fn chat_control(&self, py: Python<'_>) -> PyResult<ChatControl> {
        self.call(py, |d| Ok(ChatControl::new(d.chat_control())))
    }
    fn hotkeys(&self, py: Python<'_>) -> PyResult<Vec<Object>> {
        self.call(py, Door::hotkeys)?
            .iter()
            .map(|k| k.object(py))
            .collect()
    }
    fn bind_key(&self, py: Python<'_>, key: &Value<'_>, handler: Object) -> PyResult<()> {
        let k = od::OperatorKey::read(key)?;
        self.call(py, |d| {
            d.bind_key(k, callbacks::signal(handler, self.errors.clone()))
        })
    }
    fn repeat(&self, py: Python<'_>, c: char, n: u8) -> PyResult<()> {
        self.call(py, |d| d.repeat(c, n))
    }
    fn read_cells(&self, py: Python<'_>, rect: &Value<'_>) -> PyResult<Vec<Object>> {
        let r = Rect::read(rect)?;
        self.call(py, |d| d.read_cells(r))?
            .iter()
            .map(|x| x.object(py))
            .collect()
    }
    fn write_cells(&self, py: Python<'_>, rect: &Value<'_>, data: &Value<'_>) -> PyResult<()> {
        let r = Rect::read(rect)?;
        let data = cells(data)?;
        self.call(py, |d| d.write_cells(r, &data))
    }
    fn save_local_screen(&self, py: Python<'_>) -> PyResult<LocalScreen> {
        self.call(py, Door::save_local_screen).map(LocalScreen)
    }
    fn restore_local_screen(&self, py: Python<'_>, screen: &LocalScreen) -> PyResult<()> {
        self.call(py, |d| d.restore_local_screen(&screen.0))
    }
    fn window(
        &self,
        py: Python<'_>,
        rect: &Value<'_>,
        title: &str,
        style: &Value<'_>,
    ) -> PyResult<()> {
        let r = Rect::read(rect)?;
        let style = od::WindowStyle::read(style)?;
        self.scope(py, |s| s.window(r, title, style))
    }
    fn popup(&self, py: Python<'_>) -> PyResult<()> {
        self.scope(py, |s| {
            s.popup();
            Ok(())
        })
    }
    fn choose(&self, py: Python<'_>, value: &Value<'_>, keep: bool) -> PyResult<Object> {
        let items = value.getattr("items")?.extract::<Vec<String>>()?;
        let labels = items.iter().map(String::as_str).collect::<Vec<_>>();
        let title = field::<Option<String>>(value, "title")?;
        let menu = od::PopupMenu {
            row: field(value, "row")?,
            column: field(value, "column")?,
            title: title.as_deref(),
            items: &labels,
            allow_cancel: field(value, "allow_cancel")?,
            pulldown: field(value, "pulldown")?,
        };
        if keep {
            self.scope(py, |s| s.choose(menu))
        } else {
            self.call(py, |d| d.popup_menu(menu))
        }?
        .object(py)
    }
    fn pop(&self, py: Python<'_>) -> PyResult<()> {
        self.scope(py, Owner::pop)
    }
    fn request(&self, py: Python<'_>, name: &str) -> PyResult<()> {
        self.scope(py, |s| s.request(name))
    }
    fn acquired(
        &self,
        py: Python<'_>,
        timeout: Option<Duration>,
        until: Option<Duration>,
    ) -> PyResult<bool> {
        self.scope(py, |s| s.acquired(wait(timeout, until)))
    }
    fn bitmap(
        &self,
        py: Python<'_>,
        width: u32,
        height: u32,
        colors: u16,
        aspect: Option<(u32, u32)>,
    ) -> PyResult<()> {
        self.scope(py, |s| {
            s.bitmap(od::BitmapMode {
                width,
                height,
                colors,
                aspect_ratio: aspect,
            })
        })
    }
    fn present(
        &self,
        py: Python<'_>,
        pixels: &[u8],
        stride: u32,
        palette: Vec<[u8; 3]>,
    ) -> PyResult<()> {
        self.scope(py, |s| s.present(pixels, stride, &palette))
    }
    fn pointer(&self, py: Python<'_>, visible: bool) -> PyResult<()> {
        self.scope(py, |s| s.pointer(visible))
    }
    fn bitmap_event(
        &self,
        py: Python<'_>,
        timeout: Option<Duration>,
        until: Option<Duration>,
    ) -> PyResult<Object> {
        use od::{BitmapEvent::*, MouseAction::*};
        let event = self.scope(py, |s| s.wait(wait(timeout, until)))?;
        let ty = class(py, "BitmapEvent")?;
        Ok(match event {
            None => py.None(),
            Some(Key(k)) => ty.call1(("key", byte_key(py, k)?))?.unbind(),
            Some(Close) => ty.call1(("close",))?.unbind(),
            Some(Mouse {
                action,
                position,
                buttons,
            }) => {
                let (kind, delta) = match action {
                    Move => ("move", None),
                    Button => ("button", None),
                    Wheel {
                        horizontal,
                        vertical,
                    } => ("wheel", Some((horizontal, vertical))),
                };
                ty.call1((kind, py.None(), position, buttons.object(py)?, delta))?
                    .unbind()
            }
        })
    }
    fn byte_event(
        &self,
        py: Python<'_>,
        mode: &Value<'_>,
        timeout: Option<Duration>,
        until: Option<Duration>,
    ) -> PyResult<Object> {
        let mode = od::InputMode::read(mode)?;
        let Some(e) = self.call(py, |d| d.read_byte_event(mode, wait(timeout, until)))? else {
            return Ok(py.None());
        };
        Ok(class(py, "ByteEvent")?
            .call1((source(py, e.source)?, byte_key(py, e.key)?))?
            .unbind())
    }
    fn key_byte(&self, py: Python<'_>, block: bool) -> PyResult<Option<u8>> {
        if block {
            self.call(py, Door::read_key_byte).map(Some)
        } else {
            self.call(py, Door::poll_key_byte)
        }
    }
    fn last_key_source(&self, py: Python<'_>) -> PyResult<Object> {
        source(py, self.call(py, Door::last_key_source)?)
    }
    #[pyo3(signature = (message, enter_only, after, deadline, style))]
    fn pause(
        &self,
        py: Python<'_>,
        message: &str,
        enter_only: bool,
        after: (bool, bool),
        deadline: Option<Duration>,
        style: (bool, Option<u8>),
    ) -> PyResult<char> {
        let options = read_options((false, false, false, 0, 0, after.0, after.1), deadline);
        self.call(py, |d| {
            d.pause_with(message, enter_only, options, style.0, style.1)
        })
    }
    #[allow(clippy::too_many_arguments)]
    #[pyo3(signature = (items, bounds, legends, colors, after, deadline))]
    fn select_page(
        &self,
        py: Python<'_>,
        items: Vec<String>,
        bounds: (u32, u16, u32),
        legends: (String, String, String),
        colors: (u8, u8),
        after: (bool, bool),
        deadline: Option<Duration>,
    ) -> PyResult<Option<(u32, bool)>> {
        let mut page = od::ChoicePage::new(bounds.0, bounds.1);
        page.first = bounds.2;
        (page.previous, page.next, page.quit) = legends;
        (page.label_attribute, page.prompt_attribute) = colors;
        let labels = items.iter().map(String::as_str).collect::<Vec<_>>();
        let options = read_options((false, false, false, 0, 0, after.0, after.1), deadline);
        self.call(py, |d| d.select_page(&labels, &page, options))
    }
    #[pyo3(signature = (items, page_size, after, deadline))]
    fn select(
        &self,
        py: Python<'_>,
        items: Vec<String>,
        page_size: usize,
        after: (bool, bool),
        deadline: Option<Duration>,
    ) -> PyResult<Option<usize>> {
        let options = read_options((false, false, false, 0, 0, after.0, after.1), deadline);
        let labels = items.iter().map(String::as_str).collect::<Vec<_>>();
        self.call(py, |d| d.select(&labels, page_size, options))
    }
    #[allow(clippy::too_many_arguments)]
    #[pyo3(signature = (bounds, display, default, invalid, deadline, attribute))]
    fn read_int(
        &self,
        py: Python<'_>,
        bounds: (i32, i32),
        display: (bool, bool, bool, u8, u32, bool, bool),
        default: Option<i32>,
        invalid: Option<&str>,
        deadline: Option<Duration>,
        attribute: Option<u8>,
    ) -> PyResult<Option<i32>> {
        let options = read_options(display, deadline);
        self.call(py, |d| match attribute {
            Some(attr) => d.read_int_styled(bounds.0..=bounds.1, default, invalid, attr, options),
            None => d.read_int(bounds.0..=bounds.1, default, invalid, options),
        })
    }
    #[pyo3(signature = (capacity, utf8, display, keys, default, deadline))]
    #[allow(clippy::too_many_arguments)]
    fn read_prompt(
        &self,
        py: Python<'_>,
        capacity: usize,
        utf8: bool,
        display: (bool, bool, bool, u8, u32, bool, bool, bool, bool, bool),
        keys: Option<&str>,
        default: Option<char>,
        deadline: Option<Duration>,
    ) -> PyResult<Option<Vec<u8>>> {
        let (echo, newline, no_edit, mask, cancel, local, remote, discard, controls, cp437_only) =
            display;
        let mut options = read_options(
            (echo, newline, no_edit, mask, cancel, local, remote),
            deadline,
        );
        options.discard = discard;
        options.controls = controls;
        options.cp437_only = cp437_only;
        self.call(py, |d| match keys {
            Some("") => Ok(d.read_char(options)?.map(|c| c.to_string().into_bytes())),
            Some(keys) => Ok(d
                .answer_with(keys, default, options)?
                .map(|c| vec![c as u8])),
            None if utf8 => Ok(d.read_line_with(capacity, options)?.map(String::into_bytes)),
            None => d.read_cp437(capacity, options),
        })
    }
    fn answer_byte(&self, py: Python<'_>, choices: &[u8]) -> PyResult<u8> {
        self.call(py, |d| d.answer_byte(choices))
    }
    fn line_bytes(&self, py: Python<'_>, capacity: usize, min: u8, max: u8) -> PyResult<Vec<u8>> {
        self.call(py, |d| d.read_line_bytes(capacity, min..=max))
    }
    fn edit_field(
        &self,
        py: Python<'_>,
        format: &str,
        initial: Option<&[u8]>,
        options: &Value<'_>,
    ) -> PyResult<Object> {
        let cp437: bool = field(options, "cp437")?;
        let input = if field(options, "unrestricted")? {
            od::EditorInput::Unrestricted
        } else if cp437 {
            od::EditorInput::Cp437
        } else {
            od::EditorInput::Normal
        };
        let options = od::FieldOptions::read(options)?;
        self.call(py, |d| {
            d.edit_field_with_input(format, initial, options, input)
        })?
        .object(py)
    }
    fn edit_multiline(
        &self,
        py: Python<'_>,
        initial: &[u8],
        options: &Value<'_>,
        menu: Option<Object>,
    ) -> PyResult<Object> {
        let input = if field(options, "cp437")? {
            od::EditorInput::Cp437
        } else {
            od::EditorInput::Normal
        };
        let options = od::MultilineOptions::read(options)?;
        let errors = Errors::default();
        let result = self.call(py, |d| {
            d.edit_multiline_with_input(initial, options, input, |door, text| {
                let Some(menu) = menu.as_ref() else {
                    return Ok(od::MenuAction::Exit);
                };
                Ok(errors.run(od::MenuAction::Exit, |py| {
                    EDITOR.with(|slot| {
                        slot.lend(door, || {
                            od::MenuAction::read(&menu.bind(py).call1((PyBytes::new(py, text),))?)
                        })
                    })
                }))
            })
        });
        errors.take()?;
        result?.object(py)
    }
    fn hotkey_menu(
        &self,
        py: Python<'_>,
        path: PathBuf,
        choices: &[u8],
        block: bool,
    ) -> PyResult<Object> {
        let mode = if block {
            od::MenuWait::Wait
        } else {
            od::MenuWait::DuringDisplay
        };
        self.call(py, |d| d.hotkey_menu(path, choices, mode))?
            .object(py)
    }
    fn split_command_line(&self, py: Python<'_>, command: &[u8]) -> PyResult<Vec<Vec<u8>>> {
        self.call(py, |d| d.split_command_line(command))
    }
    fn program(
        &self,
        py: Python<'_>,
        path: PathBuf,
        args: Vec<OsString>,
        env: Option<Vec<(OsString, OsString)>>,
        arg0: Option<OsString>,
        block: bool,
    ) -> PyResult<i16> {
        let mut p = od::Program::new(path).args(args);
        if let Some(env) = env {
            p = p.environment(env)
        }
        if let Some(arg0) = arg0 {
            p = p.arg0(arg0)
        }
        self.call(py, |d| {
            if block {
                d.run_program(&p)
            } else {
                d.launch_program(&p).map(|_| 0)
            }
        })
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
    fn try_set_cursor(&self, py: Python<'_>, row: u16, col: u16) -> PyResult<bool> {
        self.call(py, |d| d.try_set_cursor(row, col))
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

    fn scroll(
        &self,
        py: Python<'_>,
        rect: (u16, u16, u16, u16),
        distance: i32,
        overwrite: bool,
    ) -> PyResult<()> {
        self.call(py, |d| {
            d.scroll_with(
                Rect::new(rect.0, rect.1, rect.2, rect.3),
                distance,
                if overwrite {
                    od::ScrollMode::Overwrite
                } else {
                    od::ScrollMode::Clear
                },
            )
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

    fn poll_input(&self, py: Python<'_>) -> PyResult<Option<(Event, Duration)>> {
        let Some(input) = self.call(py, Door::poll_input)? else {
            return Ok(None);
        };
        let remote = input.event.source == InputSource::Remote;
        let (kind, ch, num) = key(input.event.key)?;
        Ok(Some(((remote, kind.into(), ch, num), input.arrival)))
    }

    fn event(&self, py: Python<'_>, ms: u64, until: Option<Duration>) -> PyResult<Option<Event>> {
        let Some(e) = self.call(py, |d| match until {
            Some(limit) => d.read_event_until(limit),
            None => d.read_event_timeout(Duration::from_millis(ms)),
        })?
        else {
            return Ok(None);
        };
        let remote = match e.source {
            InputSource::Remote => true,
            InputSource::Local => false,
            _ => return Err(Unsupported::new_err("unknown input source")),
        };
        let (kind, ch, num) = key(e.key)?;
        Ok(Some((remote, kind.into(), ch, num)))
    }

    fn log(&self, py: Python<'_>, text: String) -> PyResult<()> {
        self.call(py, |d| d.log(&text))
    }

    fn menu(&self, py: Python<'_>, path: PathBuf, choices: String) -> PyResult<Option<char>> {
        self.call(py, |d| d.menu(path, &choices))
    }

    fn can_page(&self, py: Python<'_>) -> PyResult<bool> {
        self.call(py, Door::can_page)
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

    fn suppress(&self, py: Python<'_>) -> PyResult<()> {
        self.scope(py, Owner::suppress)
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

#[pyfunction]
fn is_stream_socket(handle: usize) -> bool {
    od::DoorBuilder::is_stream_socket(handle)
}

#[pyfunction]
fn fit_text(text: &str, cells: usize, replacement: u8) -> String {
    od::Terminal::fit_text_with(text, cells, Some(replacement))
}

#[pyfunction]
#[pyo3(signature = (enc, text, replacement=None))]
fn encode(enc: &Value<'_>, text: &str, replacement: Option<&[u8]>) -> PyResult<Vec<u8>> {
    let enc = Encoding::read(enc)?;
    match replacement {
        None => enc.encode(text).map_err(translate),
        Some([]) => Ok(enc.encode_with(text, None)),
        Some([byte]) => Ok(enc.encode_with(text, Some(*byte))),
        Some(_) => Err(pyo3::exceptions::PyValueError::new_err(
            "expected at most one byte",
        )),
    }
}
#[pyfunction]
fn decode(enc: &Value<'_>, data: &[u8]) -> PyResult<String> {
    Encoding::read(enc)?.decode(data).map_err(translate)
}
#[pyfunction]
fn writeback_info() -> Option<(i32, u8, Option<PathBuf>, Option<i32>)> {
    od::writeback_info().map(|info| (info.code, info.issue as u8, info.path, info.system_error))
}

#[pyfunction]
fn writeback_error() -> Option<i32> {
    od::writeback_error()
}

#[pyfunction]
fn exit_info() -> Option<(u8, i32, bool, i16, bool, bool)> {
    od::exit_info().map(|info| {
        (
            info.reason as u8,
            info.errorlevel,
            info.hangup,
            info.minutes_remaining,
            info.ansi,
            info.rip,
        )
    })
}

#[pyfunction]
fn split_command_line(command: &[u8]) -> PyResult<Vec<Vec<u8>>> {
    od::DoorBuilder::split_command_line(command).map_err(translate)
}

#[pymodule]
fn _native(m: &Bound<'_, PyModule>) -> PyResult<()> {
    m.add_class::<Session>()?;
    m.add_class::<SavedCaller>()?;
    m.add_class::<Canvas>()?;
    m.add_class::<LocalTerminal>()?;
    m.add_class::<FileLock>()?;
    m.add_class::<worker::Worker>()?;
    m.add_class::<LocalScreen>()?;
    m.add_class::<ChatControl>()?;
    m.add_class::<PersonalityContext>()?;
    m.add("API_REVISION", od::API_REVISION)?;
    m.add("HEADER_VERSION", od::HEADER_VERSION)?;
    m.add("USAGE", od::USAGE)?;
    m.add_function(wrap_pyfunction!(writeback_error, m)?)?;
    m.add_function(wrap_pyfunction!(writeback_info, m)?)?;
    m.add_function(wrap_pyfunction!(exit_info, m)?)?;
    m.add_function(wrap_pyfunction!(encode, m)?)?;
    m.add_function(wrap_pyfunction!(is_stream_socket, m)?)?;
    m.add_function(wrap_pyfunction!(fit_text, m)?)?;
    m.add_function(wrap_pyfunction!(decode, m)?)?;
    m.add_function(wrap_pyfunction!(split_command_line, m)?)?;
    m.add_class::<SavedScreen>()?;
    macro_rules! errors {
        ($($name:ident),*) => { $(m.add(stringify!($name),m.py().get_type::<$name>())?;)* };
    }
    errors!(
        InvalidInput,
        DoorError,
        OwnershipError,
        InitializationError,
        SessionEnded,
        Disconnected,
        TimeExpired,
        Unsupported,
        SectionNotFound,
        NativeError
    );
    Ok(())
}
