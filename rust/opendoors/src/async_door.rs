//! The native owner and its thread-local callbacks never cross the channel.
use crate::{
    backend::Wait, builder::combine, input::Line, Connection, Door, Error, Inactivity, InputEvent,
    Key, Notification, Result, Shutdown, SystemInfo, Terminal, TimeRemaining, User,
};
use std::{
    future::Future,
    panic::{catch_unwind, AssertUnwindSafe},
    pin::Pin,
    sync::{Arc, Mutex},
    task::{Context, Poll, Waker},
    time::{Duration, Instant},
};

const SLICE: Duration = Duration::from_millis(25);

mod worker;
pub use worker::Worker;

struct Mailbox<T> {
    result: Option<Result<T>>,
    waker: Option<Waker>,
}

struct Reply<T>(Arc<Mutex<Mailbox<T>>>);

impl<T> Future for Reply<T> {
    type Output = Result<T>;
    fn poll(self: Pin<&mut Self>, cx: &mut Context<'_>) -> Poll<Self::Output> {
        let mut slot = self.0.lock().unwrap();
        if let Some(result) = slot.result.take() {
            return Poll::Ready(result);
        }
        slot.waker = Some(cx.waker().clone());
        Poll::Pending
    }
}

#[derive(Default)]
struct State {
    door: Option<Door>,
    failure: Option<Error>,
}

impl State {
    fn idle(&mut self) {
        if self.failure.is_none() {
            if let Some(door) = self.door.as_mut() {
                self.failure = door.poll().and_then(|()| door.check_callbacks()).err();
            }
        }
    }

    fn active(&mut self) -> Result<&mut Door> {
        if let Some(error) = self.failure.take() {
            return Err(error);
        }
        self.door.as_mut().ok_or(Error::SessionEnded)
    }
}

/// Executor-independent asynchronous access to a single [Door].
///
/// Enable the `async` feature. Construct the session and any non-Send hooks
/// inside [Self::open]. The worker polls the kernel while the application
/// awaits other work. Dropping the handle requests background cleanup.
/// Await [Self::finish] to observe shutdown errors.
pub struct AsyncDoor {
    worker: Worker<State>,
    // Keep ownership of the outstanding slice even if the calling future is
    // dropped between the native dequeue and the executor's next poll.
    pending: Option<Reply<Option<InputEvent>>>,
}

impl AsyncDoor {
    /// Run the factory on the owner thread. On Unix arrange SIGHUP delivery
    /// in the host and set `host_managed_sighup(true)` before initialization.
    pub async fn open(factory: impl FnOnce() -> Result<Door> + Send + 'static) -> Result<Self> {
        let door = Self {
            worker: Worker::start(State::default, State::idle)?,
            pending: None,
        };
        door.submit(move |state| {
            state.door = Some(factory()?);
            Ok(())
        })?
        .await?;
        Ok(door)
    }

    fn submit<T: Send + 'static>(
        &self,
        job: impl FnOnce(&mut State) -> Result<T> + Send + 'static,
    ) -> Result<Reply<T>> {
        let slot = Arc::new(Mutex::new(Mailbox {
            result: None,
            waker: None,
        }));
        let sender = Arc::downgrade(&slot);
        self.worker.post(move |state| {
            if sender.strong_count() == 0 {
                return;
            }
            let result = catch_unwind(AssertUnwindSafe(|| job(state)))
                .unwrap_or(Err(Error::CallbackPanicked));
            if let Some(slot) = sender.upgrade() {
                let wake = {
                    let mut slot = slot.lock().unwrap();
                    slot.result = Some(result);
                    slot.waker.take()
                };
                if let Some(w) = wake {
                    w.wake();
                }
            }
        })?;
        Ok(Reply(slot))
    }

    /// Run a synchronous operation on the worker. Return owned data.
    /// An operation already in progress runs to completion even if the future
    /// is dropped. Use the async input methods for cancellable waits.
    pub async fn call<T: Send + 'static>(
        &mut self,
        work: impl FnOnce(&mut Door) -> Result<T> + Send + 'static,
    ) -> Result<T> {
        self.submit(move |state| work(state.active()?))?.await
    }

    /// Read [crate::writeback_info] after explicit or automatic shutdown.
    pub fn writeback_info(&self) -> Option<crate::WritebackInfo> {
        crate::writeback_info()
    }

    /// Read the [crate::writeback_error] after explicit or automatic shutdown.
    pub fn writeback_error(&self) -> Option<i32> {
        crate::writeback_error()
    }

    /// Read the saved shutdown snapshot without scheduling worker activity.
    pub fn exit_info(&self) -> Option<crate::ExitInfo> {
        crate::exit_info()
    }

    /// Apply [Door::set_door_time_limit] on the owning thread.
    pub async fn set_door_time_limit(&mut self, limit: Duration, warning: Duration) -> Result<()> {
        self.call(move |d| d.set_door_time_limit(limit, warning))
            .await
    }

    /// Apply [Door::set_door_deadline] on the owning thread.
    pub async fn set_door_deadline(&mut self, deadline: Duration, warning: Duration) -> Result<()> {
        self.call(move |d| d.set_door_deadline(deadline, warning))
            .await
    }
    /// Clear the active runtime deadline.
    pub async fn clear_door_deadline(&mut self) -> Result<()> {
        self.call(Door::clear_door_deadline).await
    }
    /// Install literal messages on the owning thread.
    pub async fn set_door_messages(
        &mut self,
        warning: Option<&str>,
        expiry: Option<&str>,
    ) -> Result<()> {
        let (w, e) = (warning.map(str::to_owned), expiry.map(str::to_owned));
        self.call(move |d| d.set_door_messages(w.as_deref(), e.as_deref()))
            .await
    }
    /// Compare the active limits on the owning thread.
    pub async fn effective_time(&mut self) -> Result<crate::TimeBudget> {
        self.call(Door::effective_time).await
    }

    /// Change silent mode on the owning thread.
    pub async fn set_silent(&mut self, silent: bool) -> Result<()> {
        self.call(move |d| d.set_silent(silent)).await
    }

    /// Service the kernel immediately.
    pub async fn poll(&mut self) -> Result<()> {
        self.call(Door::poll).await
    }
    /// Copy the caller profile.
    pub async fn user(&mut self) -> Result<User> {
        self.call(Door::user).await
    }
    /// Copy the system information.
    pub async fn system(&mut self) -> Result<SystemInfo> {
        self.call(Door::system).await
    }
    /// Copy terminal capabilities.
    pub async fn terminal(&mut self) -> Result<Terminal> {
        self.call(Door::terminal).await
    }
    /// Check the carrier.
    pub async fn connection(&mut self) -> Result<Connection> {
        self.call(Door::connection).await
    }
    /// Read the native session clock.
    pub async fn elapsed(&mut self) -> Result<Duration> {
        self.call(Door::elapsed).await
    }
    /// Read the caller's time balance.
    pub async fn time_remaining(&mut self) -> Result<TimeRemaining> {
        self.call(Door::time_remaining).await
    }
    /// Read the inactivity policy.
    pub async fn inactivity(&mut self) -> Result<Inactivity> {
        self.call(Door::inactivity).await
    }
    /// Restart the inactivity interval.
    pub async fn reset_inactivity(&mut self) -> Result<()> {
        self.call(Door::reset_inactivity).await
    }
    /// Drain notifications, including the final ones after shutdown.
    pub async fn drain_notifications(&mut self) -> Result<Vec<Notification>> {
        self.submit(|s| {
            Ok(s.door
                .as_mut()
                .ok_or(Error::SessionEnded)?
                .drain_notifications())
        })?
        .await
    }
    /// Write text using the session encoding.
    pub async fn print(&mut self, text: impl Into<String>) -> Result<()> {
        let text = text.into();
        self.call(move |d| d.print(text)).await
    }
    /// Display literal text in a temporary PC attribute when supported.
    pub async fn print_literal(&mut self, text: impl Into<String>, attribute: u8) -> Result<()> {
        let text = text.into();
        self.call(move |d| d.print_literal(text, attribute)).await
    }
    /// Write a line of text.
    pub async fn println(&mut self, text: impl Into<String>) -> Result<()> {
        let text = text.into();
        self.call(move |d| d.println(text)).await
    }
    /// Clear the terminal.
    pub async fn clear_screen(&mut self) -> Result<()> {
        self.call(Door::clear_screen).await
    }

    /// Delay while servicing the kernel. Cancellation stops further slices.
    pub async fn sleep(&mut self, duration: Duration) -> Result<()> {
        Wait::relative(duration)?;
        let start = Instant::now();
        loop {
            let slice = duration.saturating_sub(start.elapsed()).min(SLICE);
            self.call(move |d| d.sleep(slice)).await?;
            if start.elapsed() >= duration {
                return Ok(());
            }
        }
    }

    async fn next(&mut self, until: Option<Duration>, poll: bool) -> Result<Option<InputEvent>> {
        loop {
            let resumed = self.pending.is_some();
            if !resumed {
                self.pending = Some(self.submit(move |s| {
                    let d = s.active()?;
                    if poll {
                        return d.poll_event();
                    }
                    if let Some(end) = until {
                        let slice = end.min(d.elapsed()? + SLICE);
                        d.read_event_until(slice)
                    } else {
                        d.read_event_timeout(SLICE)
                    }
                })?);
            }
            let result = self.pending.as_mut().unwrap().await;
            self.pending = None;
            let event = result?;
            if event.is_some() || (poll && !resumed) {
                return Ok(event);
            }
            if let Some(end) = until {
                if self.elapsed().await? >= end {
                    return Ok(None);
                }
            }
        }
    }

    /// Wait for input. Dropping the future preserves an uncollected event
    /// for the next async read, even if the worker already dequeued it.
    pub async fn read_event(&mut self) -> Result<InputEvent> {
        self.next(None, false).await?.ok_or(Error::SessionEnded)
    }
    /// Wait for a key without its source.
    pub async fn read_key(&mut self) -> Result<Key> {
        Ok(self.read_event().await?.key)
    }
    /// Poll using the native escape-sequence translation rules.
    pub async fn poll_event(&mut self) -> Result<Option<InputEvent>> {
        self.next(None, true).await
    }
    /// Translate queued bytes without waiting for a continuation.
    pub async fn poll_input(&mut self) -> Result<Option<crate::TimedInput>> {
        self.call(Door::poll_input).await
    }
    /// Wait up to one relative timeout. Zero selects [Self::poll_event].
    pub async fn read_event_timeout(&mut self, timeout: Duration) -> Result<Option<InputEvent>> {
        Wait::relative(timeout)?;
        if timeout.is_zero() {
            return self.poll_event().await;
        }
        let end = self.elapsed().await? + timeout;
        self.read_event_until(end).await
    }
    /// Wait until a deadline on [Self::elapsed].
    pub async fn read_event_until(&mut self, end: Duration) -> Result<Option<InputEvent>> {
        Wait::until(end)?;
        if self.elapsed().await? >= end {
            return Ok(None);
        }
        self.next(Some(end), false).await
    }
    /// Discard queued and partially decoded input.
    pub async fn clear_input(&mut self) -> Result<()> {
        self.pending = None;
        self.call(Door::clear_input).await
    }
    /// Read an edited line. Cancelling leaves already echoed edits in place.
    pub async fn read_line(&mut self, capacity: usize) -> Result<String> {
        let mut line = self.call(move |d| Line::new(d, capacity)).await?;
        loop {
            let event = self.read_event().await?;
            let done;
            (line, done) = self
                .call(move |d| {
                    let done = line.accept(d, event)?;
                    Ok((line, done))
                })
                .await?;
            if done {
                return Ok(line.text);
            }
        }
    }

    /// Shut down with explicit exit options.
    pub async fn shutdown(self, options: Shutdown) -> Result<()> {
        self.submit(move |s| {
            let door = s.door.take().ok_or(Error::SessionEnded)?;
            combine(s.failure.take().map_or(Ok(()), Err), door.shutdown(options))
        })?
        .await
    }
    /// Return to the BBS.
    pub async fn finish(self) -> Result<()> {
        self.shutdown(Shutdown {
            code: 0,
            hangup: false,
        })
        .await
    }
    /// Request disconnection at shutdown.
    pub async fn hangup(self) -> Result<()> {
        self.shutdown(Shutdown {
            code: 0,
            hangup: true,
        })
        .await
    }
}
