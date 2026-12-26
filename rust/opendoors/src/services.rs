use crate::{backend::Wait, builder::combine, Door, DoorBuilder, Error, Result};
use std::{
    path::{Path, PathBuf},
    time::Duration,
};

/// Asynchronous facts recorded during native calls, in observation order.
#[derive(Clone, Debug, Eq, PartialEq)]
#[non_exhaustive]
pub enum Notification {
    /// The native before-chat hook ran.
    ChatStarted,
    /// The native after-chat hook ran.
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

/// When to accept choices from a display file.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum MenuWait {
    /// Return when display finishes, even without a choice.
    DuringDisplay,
    /// Keep accepting input until a choice is made.
    Wait,
}

/// Outcome of [Door::hotkey_menu].
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum MenuResult {
    /// The requested menu file could not be opened.
    Missing,
    /// Display finished without a choice in [MenuWait::DuringDisplay] mode.
    Displayed,
    /// Accepted byte in the spelling supplied by the application.
    Selected(u8),
}

/// A pending ticket keeps its queue position until acquisition or cancellation.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
#[must_use]
pub enum ReservationStatus {
    /// The reservation is held and the protected files may be opened.
    Acquired,
    /// The request is still queued. Wait before opening protected files.
    Pending,
}

/// Exclusive borrow of a door with an outstanding reservation request.
/// Wait for acquisition before accessing shared files. Close those files
/// before calling [Self::end]. Drop cancels or releases on a best-effort basis.
#[must_use]
pub struct Reservation<'a> {
    door: &'a mut Door,
    active: bool,
}

impl Reservation<'_> {
    /// Borrow the session between waits. Only one request can be active.
    pub fn door(&mut self) -> &mut Door {
        self.door
    }

    /// Scan once without waiting for a busy registry or another node.
    pub fn poll(&mut self) -> Result<ReservationStatus> {
        self.wait_timeout(Duration::ZERO)
    }

    /// Wait indefinitely while servicing the cooperative kernel.
    pub fn wait(&mut self) -> Result<()> {
        let wait = self.door.session.wait(None)?;
        self.acquire(wait)
    }

    /// Wait for up to the given interval, preserving a pending ticket.
    pub fn wait_timeout(&mut self, duration: Duration) -> Result<ReservationStatus> {
        self.check(Wait::relative(duration)?)
    }

    /// Wait until a deadline measured by [Door::elapsed]. An expired
    /// deadline leaves an unacquired request pending without scanning.
    pub fn wait_until(&mut self, deadline: Duration) -> Result<ReservationStatus> {
        self.check(Wait::until(deadline)?)
    }

    /// Release an acquired reservation or cancel a pending request.
    pub fn end(mut self) -> Result<()> {
        self.release()
    }

    fn acquire(&mut self, wait: Wait) -> Result<()> {
        match self.check(wait)? {
            ReservationStatus::Acquired => Ok(()),
            ReservationStatus::Pending => Err(Error::Timeout),
        }
    }

    fn check(&mut self, wait: Wait) -> Result<ReservationStatus> {
        if !self.active {
            return Err(Error::Unsupported("detached reservation"));
        }
        // V6 detaches synchronization on a failed registry scan.
        let status = self.door.session.wait_reservation(wait);
        if status.is_err() {
            self.active = false;
        }
        status
    }

    fn release(&mut self) -> Result<()> {
        if std::mem::take(&mut self.active) {
            self.door.session.end_reservation()?;
        }
        Ok(())
    }
}

impl Drop for Reservation<'_> {
    fn drop(&mut self) {
        let _ = self.release();
    }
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
        self.defer_log = false;
        self.log_file = Some(path.into());
        self
    }

    /// Select a log path, deferring opening until [Door::open_log] or the
    /// first [Door::log]. The last log path setter wins.
    pub fn deferred_log_file(mut self, path: impl Into<PathBuf>) -> Self {
        self.defer_log = true;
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
        if choices.is_empty() || !choices.bytes().all(|b| b.is_ascii_graphic() || b == b' ') {
            return Err(Error::InvalidParameter("menu choices"));
        }
        match self.hotkey_menu(path, choices.as_bytes(), MenuWait::Wait)? {
            MenuResult::Selected(byte) => Ok(Some(char::from(byte))),
            MenuResult::Missing | MenuResult::Displayed => Ok(None),
        }
    }

    /// Display a file with single-byte choices, including CR and high
    /// bytes. Matching uses the spelling in choices. An empty choice set
    /// is useful only for display without waiting.
    pub fn hotkey_menu(
        &mut self,
        path: impl AsRef<Path>,
        choices: &[u8],
        wait: MenuWait,
    ) -> Result<MenuResult> {
        self.session.menu(path.as_ref(), choices, wait)
    }

    /// Enter the native operator chat. The operator can end it with Escape.
    /// Caller Escape does not end chat.
    pub fn chat(&mut self) -> Result<()> {
        self.session.chat()
    }

    /// Query the current native chat flag.
    pub fn chat_active(&mut self) -> Result<bool> {
        self.session.chat_active()
    }

    /// Check the current operator paging schedule without prompting.
    pub fn can_page(&mut self) -> Result<bool> {
        self.session.can_page()
    }

    /// Ask the caller for a reason, then page the operator under V6 policy.
    /// Enter cancels at the prompt.
    pub fn page_sysop(&mut self) -> Result<()> {
        self.session.page()
    }

    /// Open the configured activity log, or the native default DOOR.LOG
    /// if no path was configured. Repeated opens preserve the same stream.
    pub fn open_log(&mut self) -> Result<()> {
        self.session.open_log()
    }

    /// Query the native logging policy. An enabled policy alone does not
    /// mean the door has opened a log.
    pub fn logging_enabled(&mut self) -> Result<bool> {
        self.session.logging_enabled()
    }

    /// Suppress or resume log entries without closing an open stream.
    pub fn set_logging_enabled(&mut self, enabled: bool) -> Result<()> {
        self.session.set_logging_enabled(enabled)
    }

    /// Append and flush one line to the configured log. Omit control characters.
    pub fn log(&mut self, message: &str) -> Result<()> {
        self.session.log(message)
    }

    /// Enter a named reservation queue without waiting. The name is
    /// case-sensitive and must contain 1 to 31 printable ASCII bytes.
    pub fn request_reservation(&mut self, name: &str) -> Result<Reservation<'_>> {
        self.session.request_reservation(name)?;
        Ok(Reservation {
            door: self,
            active: true,
        })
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
        let wait = self.session.wait(Some(timeout))?;
        let mut ticket = self.request_reservation(name)?;
        let result = ticket.acquire(wait).and_then(|_| work());
        combine(result, ticket.end())
    }
}

/// Admission policy for a dedicated lock file.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum LockMode {
    /// Admit a single writer.
    Exclusive,
    /// Admit concurrent readers.
    Shared,
}

/// The locking convention used by all participants for a given path.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum LockStrategy {
    /// Original OpenDoors byte ranges.
    Portable,
    /// Unix flock or a Windows shared or exclusive lock on byte zero.
    Native,
}

/// A file reservation independent of any terminal session. Drop releases it.
#[must_use]
pub struct FileLock {
    ticket: Option<crate::backend::FileTicket>,
}

impl FileLock {
    /// Poll once with portable locks. Only contention returns Ok(None).
    pub fn try_acquire(path: impl AsRef<Path>, mode: LockMode) -> Result<Option<Self>> {
        Self::try_acquire_with(path, mode, LockStrategy::Portable)
    }

    /// Poll once using the selected convention. Filesystem errors retain their diagnostics.
    pub fn try_acquire_with(
        path: impl AsRef<Path>,
        mode: LockMode,
        strategy: LockStrategy,
    ) -> Result<Option<Self>> {
        match Self::acquire_with(path, mode, Some(Duration::ZERO), strategy) {
            Ok(ticket) => Ok(Some(ticket)),
            Err(Error::Timeout) => Ok(None),
            Err(error) => Err(error),
        }
    }

    /// Lock a dedicated file without initializing a session. Use None for
    /// indefinite waiting or Some(Duration::ZERO) to poll. Contention at
    /// expiry returns [Error::Timeout].
    pub fn acquire(
        path: impl AsRef<Path>,
        mode: LockMode,
        timeout: Option<Duration>,
    ) -> Result<Self> {
        let ticket =
            crate::backend::FileTicket::acquire(path.as_ref(), mode == LockMode::Shared, timeout)?;
        Ok(Self {
            ticket: Some(ticket),
        })
    }

    /// Acquire using an OS path and an explicit convention. OS failures
    /// retain the operation, path and underlying [std::io::Error].
    pub fn acquire_with(
        path: impl AsRef<Path>,
        mode: LockMode,
        timeout: Option<Duration>,
        strategy: LockStrategy,
    ) -> Result<Self> {
        let ticket = crate::backend::FileTicket::acquire_with(
            path.as_ref(),
            mode == LockMode::Shared,
            timeout,
            strategy == LockStrategy::Native,
        )?;
        Ok(Self {
            ticket: Some(ticket),
        })
    }

    /// Release early and report any cleanup error.
    pub fn release(mut self) -> Result<()> {
        self.ticket.take().expect("owned file lock").release()
    }
}

impl Drop for FileLock {
    fn drop(&mut self) {
        if let Some(ticket) = self.ticket.take() {
            let _ = ticket.release();
        }
    }
}

/// An exclusive console for local editing before door startup.
#[must_use]
pub struct LocalTerminal {
    pub(crate) editor: Option<crate::backend::Editor>,
}

impl LocalTerminal {
    /// Acquire the controlling terminal, independently of redirected streams.
    pub fn open() -> Result<Self> {
        Ok(Self {
            editor: Some(crate::backend::Editor::open()?),
        })
    }
    /// Read the current viewport as (columns, rows).
    pub fn size(&self) -> Result<(u16, u16)> {
        self.editor.as_ref().expect("active editor").size()
    }
    /// Try one key without waiting for incomplete input.
    pub fn poll(&mut self) -> Result<Option<crate::Key>> {
        self.editor.as_mut().expect("active editor").poll()
    }
    /// Restore terminal state and report any cleanup failure.
    pub fn close(mut self) -> Result<()> {
        self.editor.take().expect("active editor").close()
    }
}

impl Drop for LocalTerminal {
    fn drop(&mut self) {
        if let Some(t) = self.editor.take() {
            let _ = t.close();
        }
    }
}
