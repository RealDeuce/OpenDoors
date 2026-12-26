"""Asyncio adapter. Only the Rust worker enters the synchronous Door."""
from __future__ import annotations

import argparse
import asyncio
import os
import weakref
from collections.abc import Callable, Sequence
from concurrent.futures import Future
from datetime import timedelta
from types import TracebackType
from typing import Any, Never, Self, TypeVar, Unpack, overload

from . import (
    Color, Connection, Door, Encoding, ExitInfo, WritebackInfo, Inactivity, InputEvent, Key, Notification, OwnershipError,
    Path, SystemInfo, TelnetBinary, Terminal, TimeBudget, TimeRemaining, TimedInput, User, _ErrorPolicy, _Line,
    _Startup, _milliseconds, _native, _number,
)

_T = TypeVar("_T")
_SLICE = timedelta(milliseconds=25)


class _Options(_Startup, total=False):
    name: str
    version: str
    local: bool
    silent: bool
    drop: Path
    node: int
    max_time: timedelta
    errors: _ErrorPolicy
    encoding: Encoding
    telnet_binary: TelnetBinary
    log_file: Path
    registry: Path
    notifications: bool


def _join(worker: _native.Worker, pid: int) -> None:
    # A forked child did not inherit a running worker.
    if os.getpid() == pid:
        worker.join()


class _Owner:
    """Accessed only on the worker. Never retain a reference to the dispatcher."""

    def __init__(self, door: Door):
        self.door = door
        self.failure: BaseException | None = None

    def idle(self) -> None:
        if self.door._session is not None and self.failure is None:
            try:
                self.door.poll()
                self.door.check_callbacks()
            except BaseException as exc:
                self.failure = exc

    def check(self) -> None:
        if self.failure is not None:
            exc, self.failure = self.failure, None
            raise exc

    def shutdown(self, code: int, hangup: bool) -> None:
        try:
            self.door.shutdown(code, hangup=hangup)
        except BaseException as exc:
            if self.failure is not None:
                raise BaseExceptionGroup("poll and shutdown", [self.failure, exc]) from None
            raise
        self.check()


class AsyncDoor:
    """Single-use async context manager for a worker-owned Door.

    Use the same startup keywords as Door. On Unix the host manages SIGHUP
    by default. Keep each instance on the event loop that entered it.
    """

    def __init__(self, **options: Unpack[_Options]):
        options.setdefault("host_managed_sighup", os.name == "posix")
        self._configure(Door(**options))

    def __reduce__(self) -> Never:
        raise TypeError("an AsyncDoor cannot be copied or pickled")

    def _configure(self, door: Door) -> None:
        self._owner = _Owner(door)
        self._worker: _native.Worker | None = None
        self._loop: asyncio.AbstractEventLoop | None = None
        self._pid = os.getpid()
        self._lock = asyncio.Lock()
        self._pending: asyncio.Future[InputEvent | None] | None = None

    @classmethod
    def from_args(cls, argv: Sequence[str] | None = None, **options: Any) -> Self:
        """Parse the same portable launcher arguments as Door.from_args."""
        options.setdefault("host_managed_sighup", os.name == "posix")
        instance = cls.__new__(cls)
        instance._configure(Door.from_args(argv, **options))
        return instance

    @classmethod
    def from_namespace(cls, opts: argparse.Namespace, **options: Any) -> Self:
        """Configure a worker from options registered by add_arguments."""
        options.setdefault("host_managed_sighup", os.name == "posix")
        instance = cls.__new__(cls)
        instance._configure(Door.from_namespace(opts, **options))
        return instance

    @classmethod
    async def open(cls, **options: Unpack[_Options]) -> Self:
        """Open without a context manager. Await close or hangup when done."""
        return await cls(**options).__aenter__()

    async def __aenter__(self) -> Self:
        if self._loop is not None:
            raise OwnershipError("door already entered")
        self._loop = asyncio.get_running_loop()
        self._pid = os.getpid()
        owner = self._owner
        self._worker = _native.Worker(owner.idle, owner.door.close)
        # Also stop the thread before interpreter finalization if a caller
        # forgets to close a manually opened door.
        self._join = weakref.finalize(self, _join, self._worker, self._pid)
        try:
            await self._post(Door.__enter__)
        except BaseException:
            # Startup may still be running when the task is cancelled.
            self._worker = None
            await asyncio.to_thread(self._join)
            raise
        return self

    async def __aexit__(self, typ: type[BaseException] | None, exc: BaseException | None,
                        tb: TracebackType | None) -> None:
        try:
            await self.close()
        except BaseException as cleanup:
            if exc is None:
                raise
            raise BaseExceptionGroup("application and shutdown", [exc, cleanup]) from None

    def _post(self, work: Callable[[Door], _T], *, check: bool = True) -> asyncio.Future[_T]:
        if (self._worker is None or self._pid != os.getpid()
                or self._loop is not asyncio.get_running_loop()):
            raise OwnershipError("door requires its active process and event loop")
        future: Future[_T] = Future()
        owner = self._owner

        def run() -> None:
            if not future.set_running_or_notify_cancel():
                return
            try:
                if check:
                    owner.check()
                result = work(owner.door)
            except BaseException as error:
                future.set_exception(error)
            else:
                future.set_result(result)

        self._worker.post(run)
        return asyncio.wrap_future(future)

    async def call(self, work: Callable[[Door], _T]) -> _T:
        """Run a synchronous operation on the owner. Started operations finish
        even if cancelled. Return data and keep guards inside the callable.
        """
        async with self._lock:
            return await self._post(work)

    async def shutdown(self, code: int = 0, *, hangup: bool = False) -> None:
        """Close with an exit code, optionally disconnecting the caller."""
        _number("code", code, -2147483648, 2147483647)
        if not isinstance(hangup, bool):
            raise TypeError("hangup must be a bool")
        async with self._lock:
            if self._worker is None:
                return
            owner = self._owner
            closing = self._post(lambda _: owner.shutdown(code, hangup), check=False)
            self._worker = None
            self._pending = None
            try:
                await asyncio.shield(closing)
            except asyncio.CancelledError:
                await closing
                raise
            finally:
                # Completion wakes asyncio before the worker has detached
                # from Python. Join with the GIL released before returning.
                self._join()

    async def close(self) -> None:
        """Return to the BBS."""
        await self.shutdown()

    async def finish(self) -> None:
        """Finish the session as for close()."""
        await self.close()

    async def hangup(self) -> None:
        """Request a disconnect during shutdown."""
        await self.shutdown(hangup=True)

    notify_hangup = staticmethod(Door.notify_hangup)

    @property
    def writeback_info(self) -> WritebackInfo | None:
        """Read the accounting result without scheduling work."""
        return self._owner.door.writeback_info

    @property
    def writeback_error(self) -> int | None:
        """Read the return status without scheduling work."""
        return self._owner.door.writeback_error

    @property
    def exit_info(self) -> ExitInfo | None:
        """Read the saved snapshot without entering the worker."""
        return self._owner.door.exit_info

    async def set_door_deadline(self, deadline: timedelta, warning: timedelta = timedelta()) -> None:
        """Install the absolute deadline on the owner."""
        await self.call(lambda d: d.set_door_deadline(deadline, warning))

    async def clear_door_deadline(self) -> None:
        """Remove the active runtime deadline."""
        await self.call(lambda d: d.clear_door_deadline())

    async def set_door_messages(self, warning: str | None = None, expiry: str | None = None) -> None:
        """Customize the runtime deadline messages."""
        await self.call(lambda d: d.set_door_messages(warning, expiry))

    async def effective_time(self) -> TimeBudget:
        """Compare current limits on the owner."""
        return await self.call(lambda d: d.effective_time())

    async def set_door_time_limit(self, limit: timedelta, warning: timedelta = timedelta()) -> None:
        """Start an independent allowance on the owning thread."""
        await self.call(lambda d: d.set_door_time_limit(limit, warning))

    async def set_silent(self, silent: bool) -> None:
        """Change silent mode on the owning thread."""
        await self.call(lambda d: d.set_silent(silent))

    async def poll(self) -> None:
        """Service the kernel now. The worker also polls when idle."""
        await self.call(Door.poll)

    async def user(self) -> User:
        """Copy the caller profile."""
        return await self.call(lambda d: d.user)

    async def system(self) -> SystemInfo:
        """Copy system information."""
        return await self.call(lambda d: d.system)

    async def terminal(self) -> Terminal:
        """Copy terminal capabilities."""
        return await self.call(lambda d: d.terminal)

    async def connection(self) -> Connection:
        """Check the carrier."""
        return await self.call(lambda d: d.connection)

    async def time_remaining(self) -> timedelta | TimeRemaining:
        """Read the caller's time balance."""
        return await self.call(lambda d: d.time_remaining)

    async def inactivity(self) -> Inactivity:
        """Read inactivity and warning intervals."""
        return await self.call(lambda d: d.inactivity)

    async def elapsed(self) -> timedelta:
        """Read the session clock."""
        return await self.call(lambda d: d.elapsed)

    async def reset_inactivity(self) -> None:
        """Restart the caller's inactivity timer."""
        await self.call(Door.reset_inactivity)

    async def drain_notifications(self) -> list[Notification]:
        """Read queued notifications including shutdown events."""
        async with self._lock:
            return await self._post(Door.drain_notifications, check=False)

    async def print(self, text: str, *, fg: Color | None = None, bg: Color = Color.BLACK) -> None:
        """Write literal text."""
        await self.call(lambda d: d.print(text, fg=fg, bg=bg))

    async def println(self, text: str = "", *, fg: Color | None = None, bg: Color = Color.BLACK) -> None:
        """Write a line of literal text."""
        await self.call(lambda d: d.println(text, fg=fg, bg=bg))

    async def clear_screen(self) -> None:
        """Clear the terminal."""
        await self.call(Door.clear_screen)

    async def sleep(self, duration: timedelta) -> None:
        """Delay while continuing to service the session."""
        seconds = _milliseconds(duration) / 1000
        async with self._lock:
            await self._post(Door.poll)
            await asyncio.sleep(seconds)
            await self._post(Door.poll)

    async def clear_input(self) -> None:
        """Discard queued, retained and partially decoded input."""
        async with self._lock:
            self._pending = None
            await self._post(Door.clear_input)

    async def _read(self, deadline: timedelta | None = None, *, poll: bool = False) -> InputEvent | None:
        while True:
            if deadline is not None:
                now = await self._post(lambda d: d.elapsed)
                if now >= deadline:
                    return None
            resumed = self._pending is not None
            if self._pending is None:
                if deadline is None:
                    delay = timedelta() if poll else _SLICE
                    self._pending = self._post(lambda d: d.read_event(delay))
                else:
                    end = min(now + _SLICE, deadline)
                    self._pending = self._post(lambda d: d.read_event_until(end))
            # Keep a reference across cancellation. A key may already have
            # been removed from the native queue before asyncio wakes us.
            try:
                event = await asyncio.shield(self._pending)
            except asyncio.CancelledError:
                raise
            except BaseException:
                self._pending = None
                raise
            self._pending = None
            if event is not None or (poll and not resumed):
                return event

    @overload
    async def read_event(self, timeout: None = None) -> InputEvent: ...
    @overload
    async def read_event(self, timeout: timedelta) -> InputEvent | None: ...
    async def read_event(self, timeout: timedelta | None = None) -> InputEvent | None:
        """Read one decoded event. Cancellation preserves an uncollected key."""
        async with self._lock:
            if timeout is None:
                return await self._read()
            ms = _milliseconds(timeout)
            if ms == 0:
                return await self._read(poll=True)
            start = await self._post(lambda d: d.elapsed)
            return await self._read(start + timedelta(milliseconds=ms))

    async def read_event_timeout(self, timeout: timedelta) -> InputEvent | None:
        """Wait up to a relative timeout."""
        return await self.read_event(timeout)

    async def read_event_until(self, deadline: timedelta) -> InputEvent | None:
        """Wait until an absolute session deadline."""
        if not isinstance(deadline, timedelta):
            raise TypeError("deadline must be a timedelta")
        if deadline < timedelta() or deadline >= timedelta(seconds=2**32):
            raise ValueError("deadline out of range")
        async with self._lock:
            return await self._read(deadline)

    async def poll_input(self) -> TimedInput | None:
        """Translate queued bytes without waiting for a continuation."""
        return await self.call(Door.poll_input)

    async def poll_event(self) -> InputEvent | None:
        """Check for a translated event without an initial wait."""
        return await self.read_event(timedelta())

    @overload
    async def read_key(self, timeout: None = None) -> Key: ...
    @overload
    async def read_key(self, timeout: timedelta) -> Key | None: ...
    async def read_key(self, timeout: timedelta | None = None) -> Key | None:
        """Read a key, optionally with a timeout."""
        event = await self.read_event(timeout)
        return None if event is None else event.key

    async def read_line(self, max_bytes: int) -> str:
        """Read and echo one edited line. Cancellation leaves prior edits visible."""
        async with self._lock:
            line = await self._post(lambda d: _Line(d, max_bytes))
            while True:
                event = await self._read()
                assert event is not None
                result = await self._post(lambda d: line.accept(d, event))
                if result is not None:
                    return result
