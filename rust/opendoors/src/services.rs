use crate::{Door, DoorBuilder, Result};
use std::{
    path::{Path, PathBuf},
    time::Duration,
};

/// Asynchronous facts recorded during native calls, in observation order.
#[derive(Clone, Debug, Eq, PartialEq)]
#[non_exhaustive]
pub enum Notification {
    ChatStarted,
    ChatEnded,
    /// Native time or inactivity message, truncated to 160 CP437 bytes.
    TimeMessage(String),
    /// An explicit carrier check observed a disconnected remote caller.
    Disconnected,
    /// V6 began shutdown. The hook does not identify its cause.
    SessionEnding,
    /// Number of newer notifications dropped since the previous drain.
    Overflow(usize),
}

impl DoorBuilder {
    /// Queue notifications. This takes over the native time message hook,
    /// so the application is responsible for displaying those messages.
    pub fn notifications(mut self) -> Self {
        self.notifications = true;
        self
    }

    /// Open a native activity log during startup (up to 79 path bytes).
    /// If startup fails without a native diagnostic, [Self::init] returns
    /// [crate::Error::Io] with the requested path.
    pub fn log_file(mut self, path: impl Into<PathBuf>) -> Self {
        self.log_file = Some(path.into());
        self
    }

    /// Use the same synchronization registry for all cooperating nodes.
    pub fn registry(mut self, path: impl Into<PathBuf>) -> Self {
        self.registry = Some(path.into());
        self
    }
}
impl Door {
    /// Drain up to 32 events and a trailing overflow count. No application
    /// code runs inside a C callback. This also works after a native exit,
    /// until the session owner is consumed. Input is read via [Door::read_event].
    pub fn drain_notifications(&mut self) -> Vec<Notification> {
        self.session.drain()
    }

    /// Display a native hotkey menu, returning None if the file cannot be
    /// opened. A present file waits for a printable ASCII choice.
    pub fn menu(&mut self, path: impl AsRef<Path>, choices: &str) -> Result<Option<char>> {
        self.session.menu(path.as_ref(), choices)
    }

    /// Ask the caller for a reason, then page the operator under V6 policy.
    /// Enter cancels at the prompt.
    pub fn page_sysop(&mut self) -> Result<()> {
        self.session.page()
    }

    /// Append and flush one line to the configured log. Omit control characters.
    pub fn log(&mut self, message: &str) -> Result<()> {
        self.session.log(message)
    }

    /// Run a short operation holding one named reservation. Poll once with
    /// zero timeout. Close all protected files inside the closure. The door
    /// is unavailable for prompts until the reservation is released.
    /// Both timeout and unwinding cancel the request. Unwinding performs
    /// best-effort cleanup, normal returns report release failures.
    pub fn with_reservation<T>(
        &mut self,
        name: &str,
        timeout: Duration,
        work: impl FnOnce() -> Result<T>,
    ) -> Result<T> {
        self.session.reserve(name, timeout, work)
    }
}
