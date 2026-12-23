//! Use the Rust dispatcher to keep the Python Door and its thread-local
//! native session together. Waiting for jobs never holds the interpreter lock.
use crate::{translate, Object};
use pyo3::prelude::*;

fn invoke(callback: &Object) {
    Python::try_attach(|py| {
        if let Err(error) = callback.call0(py) {
            error.write_unraisable(py, Some(callback.bind(py)));
        }
    });
}

struct Owner {
    idle: Object,
    close: Object,
}

impl Drop for Owner {
    fn drop(&mut self) {
        // A forgotten context still needs to close before thread-local teardown.
        invoke(&self.close);
    }
}

#[pyclass(module = "opendoors._native")]
pub struct Worker(Option<opendoors::binding::Worker<Owner>>);

#[pymethods]
impl Worker {
    #[new]
    fn new(idle: Object, close: Object) -> PyResult<Self> {
        let worker = opendoors::binding::Worker::start(
            move || Owner { idle, close },
            |owner| invoke(&owner.idle),
        )?;
        Ok(Self(Some(worker)))
    }

    fn post(&self, work: Object) -> PyResult<()> {
        self.0
            .as_ref()
            .ok_or_else(crate::busy)?
            .post(move |_| invoke(&work))
            .map_err(translate)
    }

    fn join(&mut self, py: Python<'_>) -> PyResult<()> {
        if let Some(worker) = self.0.take() {
            py.detach(move || worker.join()).map_err(translate)?;
        }
        Ok(())
    }
}
