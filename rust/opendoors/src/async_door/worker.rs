use super::SLICE;
use crate::{Error, Result};
use std::{sync::mpsc, thread};

type Job<S> = Box<dyn FnOnce(&mut S) + Send>;

/// Single-thread dispatcher for bindings that own their own native session.
/// Dropping the sender lets the owner clean up after the last queued job.
pub struct Worker<S> {
    tx: mpsc::Sender<Job<S>>,
    #[cfg(feature = "binding")]
    thread: thread::JoinHandle<()>,
}

impl<S: 'static> Worker<S> {
    /// Create the state on its worker and service it during idle periods.
    pub fn start(
        create: impl FnOnce() -> S + Send + 'static,
        mut idle: impl FnMut(&mut S) + Send + 'static,
    ) -> std::io::Result<Self> {
        let (tx, rx) = mpsc::channel::<Job<S>>();
        let worker = thread::Builder::new()
            .name("opendoors".into())
            .spawn(move || {
                let mut state = create();
                loop {
                    match rx.recv_timeout(SLICE) {
                        Ok(job) => job(&mut state),
                        Err(mpsc::RecvTimeoutError::Timeout) => idle(&mut state),
                        Err(mpsc::RecvTimeoutError::Disconnected) => break,
                    }
                }
            })?;
        #[cfg(not(feature = "binding"))]
        drop(worker);
        Ok(Self {
            tx,
            #[cfg(feature = "binding")]
            thread: worker,
        })
    }

    /// Queue one operation. Jobs run in submission order.
    pub fn post(&self, job: impl FnOnce(&mut S) + Send + 'static) -> Result<()> {
        self.tx.send(Box::new(job)).map_err(|_| Error::SessionEnded)
    }

    /// Drain submitted jobs and wait for all worker cleanup before the
    /// host interpreter is allowed to finalize. Release host locks first.
    /// When the last reference is released inside a job, disconnect and
    /// allow the worker to exit as soon as it has drained the queue.
    #[cfg(feature = "binding")]
    pub fn join(self) -> Result<()> {
        drop(self.tx);
        if self.thread.thread().id() == thread::current().id() {
            return Ok(());
        }
        self.thread.join().map_err(|_| Error::CallbackPanicked)
    }
}
