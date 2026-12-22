//! Python exceptions must never propagate through the C callback stack.
use crate::{busy, translate, values::*};
use opendoors::{self as od, ChatDecision, Hooks, MissingFile, PersonalityEvent};
use pyo3::{exceptions::*, prelude::*, types::PyDict};
use std::{
    cell::Cell,
    sync::{Arc, Mutex},
    thread,
};

#[derive(Default, Clone)]
pub struct Errors(Arc<Mutex<Option<PyErr>>>);
impl Errors {
    pub fn take(&self) -> PyResult<()> {
        let error = self.0.lock().unwrap().take();
        error.map_or(Ok(()), Err)
    }
    pub fn run<T>(&self, fallback: T, f: impl FnOnce(Python<'_>) -> PyResult<T>) -> T {
        match Python::attach(f) {
            Ok(v) => v,
            Err(e) => {
                let mut slot = self.0.lock().unwrap();
                if slot.is_none() {
                    *slot = Some(e);
                }
                fallback
            }
        }
    }
}

pub fn signal(f: Object, errors: Errors) -> impl Fn() + Send + Sync {
    move || errors.run((), |py| f.call0(py).map(drop))
}
pub fn callback(options: &Bound<'_, PyDict>, name: &str) -> PyResult<Option<Object>> {
    let Some(f) = options.get_item(name)? else {
        return Ok(None);
    };
    if !f.is_callable() {
        return Err(PyTypeError::new_err(format!("{name} must be callable")));
    }
    Ok(Some(f.unbind()))
}
pub fn hooks(options: &Bound<'_, PyDict>, errors: &Errors) -> PyResult<Hooks> {
    let mut hooks = Hooks::default();
    macro_rules! signals {
        ($($k:ident),*) => {
            $(if let Some(f) = callback(options, stringify!($k))? {
                hooks.$k = Some(Box::new(signal(f, errors.clone())));
            })*
        }
    }
    signals!(
        before_exit,
        after_chat,
        before_shell,
        after_shell,
        kernel,
        help,
        configure
    );
    if let Some(f) = callback(options, "before_chat")? {
        let errors = errors.clone();
        hooks.before_chat = Some(Box::new(move || {
            errors.run(ChatDecision::Cancel, |py| {
                ChatDecision::read(&f.bind(py).call0()?)
            })
        }));
    }
    if let Some(f) = callback(options, "missing_file")? {
        let errors = errors.clone();
        hooks.missing_file = Some(Box::new(move || {
            errors.run(MissingFile::Local, |py| {
                MissingFile::read(&f.bind(py).call0()?)
            })
        }));
    }
    if let Some(f) = callback(options, "local_input")? {
        let errors = errors.clone();
        hooks.local_input = Some(Box::new(move |key| {
            errors.run((), |py| f.call1(py, (key.object(py)?,)).map(drop))
        }));
    }
    if let Some(f) = callback(options, "time_message")? {
        let errors = errors.clone();
        hooks.time_message = Some(Box::new(move |text| {
            errors.run((), |py| f.call1(py, (text,)).map(drop))
        }));
    }
    Ok(hooks)
}

// The editor temporarily lends the door to its menu. A personality lends
// only a local console. Python sees checked tokens, never either pointer.
pub struct Borrow<T: 'static>(Cell<*mut T>);
impl<T> Borrow<T> {
    const fn new() -> Self {
        Self(Cell::new(std::ptr::null_mut()))
    }
    fn scoped<R>(&self, ptr: *mut T, f: impl FnOnce() -> R) -> R {
        struct Reset<'a, T>(&'a Cell<*mut T>, *mut T);
        impl<T> Drop for Reset<'_, T> {
            fn drop(&mut self) {
                self.0.set(self.1)
            }
        }
        let _reset = Reset(&self.0, self.0.replace(ptr));
        f()
    }
    pub fn lend<R>(&self, v: &mut T, f: impl FnOnce() -> R) -> R {
        self.scoped(v, f)
    }
    pub fn available(&self) -> bool {
        !self.0.get().is_null()
    }
    pub fn call<R>(&self, f: impl FnOnce(&mut T) -> od::Result<R>) -> PyResult<R> {
        let ptr = self.0.get();
        if ptr.is_null() {
            return Err(busy());
        }
        // SAFETY: only lend installs a non-null pointer, on this thread
        // within the callback's exclusive borrow. Mask it for the reborrow,
        // including on Python reentry. R cannot depend on its lifetime.
        self.scoped(std::ptr::null_mut(), || f(unsafe { &mut *ptr }))
            .map_err(translate)
    }
}
thread_local! {
    pub static EDITOR: Borrow<od::Door> = const {Borrow::new()};
    static PANEL: Borrow<od::PersonalityContext> = const {Borrow::new()};
    static CHAT: std::cell::RefCell<Option<od::ChatControl>> = const { std::cell::RefCell::new(None) };
}
#[pyclass(frozen, module = "opendoors")]
pub struct ChatControl(thread::ThreadId, u32);
impl ChatControl {
    pub fn new(control: od::ChatControl) -> Self {
        CHAT.set(Some(control));
        Self(thread::current().id(), std::process::id())
    }
    fn access(&self) -> PyResult<od::ChatControl> {
        if self.0 != thread::current().id() || self.1 != std::process::id() {
            return Err(busy());
        }
        CHAT.with_borrow(|c| c.clone().ok_or_else(busy))
    }
}
#[pymethods]
impl ChatControl {
    /// Whether an operator chat loop is active.
    fn is_active(&self) -> PyResult<bool> {
        Ok(self.access()?.is_active())
    }
    /// Request the current chat loop to stop.
    fn end(&self) -> PyResult<()> {
        self.access()?.end();
        Ok(())
    }
}

#[pyclass(frozen, module = "opendoors")]
pub struct PersonalityContext {
    active: std::sync::atomic::AtomicBool,
    thread: thread::ThreadId,
    pid: u32,
}
impl PersonalityContext {
    fn call<R>(&self, f: impl FnOnce(&mut od::PersonalityContext) -> od::Result<R>) -> PyResult<R> {
        if !self.active.load(std::sync::atomic::Ordering::Relaxed)
            || self.thread != thread::current().id()
            || self.pid != std::process::id()
        {
            return Err(busy());
        }
        PANEL.with(|slot| slot.call(f))
    }
}
pub fn personality(
    f: Object,
    errors: Errors,
) -> impl Fn(PersonalityEvent, &mut od::PersonalityContext) -> od::Result<()> {
    move |event, ctx| {
        errors.run((), |py| {
            use PersonalityEvent::*;
            let (kind, value) = match event {
                Initialize => ("Initialize", py.None()),
                Display(line) => ("Display", line.object(py)?),
                Update(line) => ("Update", line.object(py)?),
                Hotkey(key) => ("Hotkey", key.object(py)?),
                Deinitialize => ("Deinitialize", py.None()),
            };
            let event = class(py, "PersonalityEvent")?.call1((kind,))?;
            let token = Bound::new(
                py,
                PersonalityContext {
                    active: true.into(),
                    thread: thread::current().id(),
                    pid: std::process::id(),
                },
            )?;
            let result = PANEL.with(|slot| slot.lend(ctx, || f.call1(py, (event, value, &token))));
            token
                .get()
                .active
                .store(false, std::sync::atomic::Ordering::Relaxed);
            result.map(drop)
        });
        Ok(())
    }
}
#[pymethods]
impl PersonalityContext {
    /// Check for the static Windows status helpers.
    #[staticmethod]
    fn has_console_helpers() -> bool {
        od::PersonalityContext::has_console_helpers()
    }
    /// Register a personality hotkey.
    fn add_key(&self, key: &Value<'_>) -> PyResult<()> {
        let k = od::OperatorKey::read(key)?;
        self.call(|c| c.add_key(k))
    }
    /// Remove a personality hotkey.
    fn remove_key(&self, key: &Value<'_>) -> PyResult<bool> {
        let k = od::OperatorKey::read(key)?;
        self.call(|c| c.remove_key(k))
    }
    /// Caller age when known.
    #[getter]
    fn user_age(&self) -> PyResult<Option<i32>> {
        self.call(|c| c.user_age())
    }
    /// Shared status scratch text.
    #[getter]
    fn status_text(&self) -> PyResult<String> {
        self.call(|c| c.status_text())
    }
    #[setter]
    fn set_status_text(&self, text: &str) -> PyResult<()> {
        self.call(|c| c.set_status_text(text))
    }
    /// Position the local cursor.
    fn set_cursor(&self, row: u16, column: u16) -> PyResult<()> {
        self.call(|c| c.set_cursor(row, column))
    }
    /// Change the local attribute.
    fn set_attribute(&self, attribute: u8) -> PyResult<()> {
        self.call(|c| c.set_attribute(attribute))
    }
    /// Write local CP437 bytes.
    fn write_bytes(&self, data: &[u8]) -> PyResult<()> {
        self.call(|c| c.write_bytes(data))
    }
    /// Write strict CP437 text.
    fn print(&self, text: &str) -> PyResult<()> {
        self.call(|c| c.print(text))
    }
    /// Copy local cells.
    fn read_cells(&self, py: Python<'_>, rect: &Value<'_>) -> PyResult<Vec<Object>> {
        let r = od::Rect::read(rect)?;
        self.call(|c| c.read_cells(r))?
            .iter()
            .map(|x| x.object(py))
            .collect()
    }
    /// Replace local cells.
    fn write_cells(&self, rect: &Value<'_>, cells: &Value<'_>) -> PyResult<()> {
        let r = od::Rect::read(rect)?;
        let data = crate::cells(cells)?;
        self.call(|c| c.write_cells(r, &data))
    }
}
