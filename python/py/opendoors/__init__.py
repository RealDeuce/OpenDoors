"""Write a BBS door in a dedicated process using one OpenDoors session."""
from __future__ import annotations

import argparse
from collections.abc import Callable, Iterator, Sequence
from contextlib import AbstractContextManager, ContextDecorator, contextmanager
from dataclasses import dataclass
from datetime import timedelta
from enum import IntEnum, StrEnum
import os
import sys
from threading import get_ident
from types import TracebackType
from typing import TYPE_CHECKING, Literal, NamedTuple, Never, Self, TypeVar, overload
from time import monotonic_ns

from . import _native
from ._native import (
    SavedScreen as SavedScreen,
    DoorError as DoorError, OwnershipError as OwnershipError,
    InitializationError as InitializationError, SessionEnded as SessionEnded,
    Disconnected as Disconnected, TimeExpired as TimeExpired,
    Unsupported as Unsupported, NativeError as NativeError,
)

__all__ = [
    "Door", "DoorError", "OwnershipError", "InitializationError", "SessionEnded",
    "Disconnected", "TimeExpired", "Unsupported", "NativeError", "SendError",
    "User", "SystemInfo", "Terminal", "Connection", "Inactivity", "TimeRemaining",
    "Encoding", "Destination", "Color", "Rect", "Cell", "SavedScreen",
    "Key", "KeyKind", "InputEvent", "InputSource", "Notification", "NotificationKind",
    "TelnetBinary", "TelnetStatus",
]

# Keep the native exception identity and its picklable (operation, code) args.
# The extension stub declares these read-only properties for type checkers.
if not TYPE_CHECKING:
    NativeError.operation = property(lambda exc: exc.args[0], doc="Failed operation.")
    NativeError.code = property(lambda exc: exc.args[1], doc="OpenDoors error code.")

Path = str | os.PathLike[str]
_ErrorPolicy = Literal["strict", "replace"]


@dataclass(frozen=True, slots=True)
class User:
    name: str
    alias: str
    location: str
    security: int
    name_bytes: bytes
    id: bytes | None


class Encoding(StrEnum):
    CP437 = "cp437"
    UTF8 = "utf-8"


class TelnetBinary(StrEnum):
    NONE = "none"
    RECEIVE = "rx"
    TRANSMIT = "tx"
    BOTH = "both"


def _number(name: str, value: int, low: int, high: int) -> int:
    if type(value) is not int:
        raise TypeError(f"{name} must be an integer")
    if not low <= value <= high:
        raise ValueError(f"{name} must be {low} through {high}")
    return value


def _units(name: str, duration: timedelta, unit: timedelta, maximum: int) -> int:
    if not isinstance(duration, timedelta):
        raise TypeError(f"{name} must be a timedelta")
    count, remainder = divmod(duration, unit)
    if remainder:
        raise ValueError(f"{name} must be a whole multiple of {unit}")
    return _number(name, count, 0, maximum)


@dataclass(frozen=True, slots=True)
class SystemInfo:
    name: str
    sysop: str
    node: int


@dataclass(frozen=True, slots=True)
class Terminal:
    columns: int
    rows: int
    ansi: bool
    rip: bool
    encoding: Encoding


@dataclass(frozen=True, slots=True)
class Inactivity:
    timeout: timedelta
    warning: timedelta = timedelta()


class Connection(StrEnum):
    LOCAL = "local"
    CONNECTED = "connected"
    DISCONNECTED = "disconnected"


class TimeRemaining(StrEnum):
    AT_MAXIMUM = "at_maximum"


class Destination(StrEnum):
    LOCAL = "local"
    REMOTE = "remote"
    BOTH = "both"


class Color(IntEnum):
    BLACK = 0
    BLUE = 1
    GREEN = 2
    CYAN = 3
    RED = 4
    MAGENTA = 5
    BROWN = 6
    GREY = 7
    DARK_GREY = 8
    LIGHT_BLUE = 9
    LIGHT_GREEN = 10
    LIGHT_CYAN = 11
    LIGHT_RED = 12
    LIGHT_MAGENTA = 13
    YELLOW = 14
    WHITE = 15


class Rect(NamedTuple):
    left: int
    top: int
    right: int
    bottom: int


def _checked_rect(rect: Rect) -> Rect:
    if not isinstance(rect, Rect):
        raise TypeError("rect must be a Rect")
    for name, edge in zip(Rect._fields, rect):
        _number(name, edge, 0, 65535)
    return rect


class Cell(NamedTuple):
    character: str
    attribute: int


class KeyKind(StrEnum):
    CHAR = "char"
    FUNCTION = "function"
    EXTENDED = "extended"
    UP = "up"
    DOWN = "down"
    LEFT = "left"
    RIGHT = "right"
    HOME = "home"
    END = "end"
    PAGE_UP = "page_up"
    PAGE_DOWN = "page_down"
    INSERT = "insert"
    DELETE = "delete"
    SHIFT_TAB = "shift_tab"


class InputSource(StrEnum):
    LOCAL = "local"
    REMOTE = "remote"


@dataclass(frozen=True, slots=True)
class Key:
    kind: KeyKind
    char: str | None = None
    number: int | None = None


@dataclass(frozen=True, slots=True)
class InputEvent:
    source: InputSource
    key: Key


def _milliseconds(duration: timedelta) -> int:
    if not isinstance(duration, timedelta):
        raise TypeError("timeout must be a timedelta")
    ms, remainder = divmod(duration, timedelta(milliseconds=1))
    if ms < 0:
        raise ValueError("timeout cannot be negative")
    return _number("timeout", ms + int(bool(remainder)), 0, 4294967294)


def _slices(timeout: timedelta | None) -> Iterator[int]:
    """Use a single deadline. Return to Python between waits for signals."""
    if timeout is None:
        while True:
            yield 100
    left = _milliseconds(timeout)
    deadline = monotonic_ns() + left * 1_000_000
    yield min(left, 100)
    while (remaining := deadline - monotonic_ns()) > 0:
        yield min((remaining + 999_999) // 1_000_000, 100)


_T = TypeVar("_T")


class NotificationKind(StrEnum):
    CHAT_STARTED = "chat_started"
    CHAT_ENDED = "chat_ended"
    TIME_MESSAGE = "time_message"
    DISCONNECTED = "disconnected"
    SESSION_ENDING = "session_ending"
    OVERFLOW = "overflow"


@dataclass(frozen=True, slots=True)
class Notification:
    kind: NotificationKind
    message: str | None
    dropped: int | None


@dataclass(frozen=True, slots=True)
class TelnetStatus:
    mode: TelnetBinary
    reported: bool


class SendError(DoorError):
    """Inspect __cause__ and retry only unsent after a timeout."""

    def __init__(self, accepted: int, unsent: bytes):
        self.accepted = accepted
        self.unsent = unsent
        super().__init__(f"send failed after {accepted} bytes")


class Door:
    """Configure one caller session for use as a single-use context manager.

    Use local=True and silent=True for a local session without a name
    prompt. Keep door operations on the thread that entered the context.
    Use timedelta for durations and choose "strict" or "replace" for
    encoding errors. Context exit returns the caller to the BBS.
    """

    def __init__(self, *, name: str = "Door", version: str = "", local: bool = False,
                 silent: bool = False, drop: Path | None = None, node: int | None = None,
                 max_time: timedelta = timedelta(), errors: _ErrorPolicy = "strict",
                 encoding: Encoding | None = None, telnet_binary: TelnetBinary | None = None,
                 log_file: Path | None = None, registry: Path | None = None,
                 notifications: bool = False) -> None:
        for flag, value in (("local", local), ("silent", silent), ("notifications", notifications)):
            if not isinstance(value, bool):
                raise TypeError(f"{flag} must be a bool")
        if errors not in ("strict", "replace"):
            raise ValueError("errors must be strict or replace")
        if local and drop is not None:
            raise ValueError("choose local or drop")
        args: list[str] = []
        if local:
            args.append("--local")
        if drop is not None:
            args.extend(("--drop", os.fsdecode(drop)))
        if silent:
            args.append("--silent")
        if node is not None:
            args.extend(("--node", str(_number("node", node, 1, 65535))))
        args.extend(("--time", str(_units("max_time", max_time, timedelta(minutes=1), 1440))))
        if telnet_binary is not None:
            args.extend(("--telnet-binary", TelnetBinary(telnet_binary).value))
        utf8 = None if encoding is None else Encoding(encoding) == Encoding.UTF8
        self._config = (name, version, args, errors == "replace", utf8,
                        log_file, registry, notifications)
        self._session: _native.Session | None = None
        self._busy = False
        self._scopes: list[object] = []
        # The line editor returns on CR without waiting for a possible LF.
        self._after_cr: set[InputSource] = set()
        self._owner: tuple[int, int] | None = None

    @classmethod
    def from_args(cls, argv: Sequence[str] | None = None, *, name: str = "Door",
                  version: str = "", errors: _ErrorPolicy = "strict", registry: Path | None = None,
                  log_file: Path | None = None, notifications: bool = False,
                  encoding: Encoding | None = None) -> Self:
        """Parse launcher options without invoking the native exiting parser."""
        def decimal(value: str) -> int:
            if not value.isascii() or not value.isdecimal():
                raise argparse.ArgumentTypeError("expected decimal digits")
            return int(value)

        parser = argparse.ArgumentParser(prog=name, allow_abbrev=False)
        parser.add_argument("-l", "--local", action="store_const", dest="launch", const=True)
        parser.add_argument("-d", "--drop", dest="launch", metavar="PATH")
        parser.add_argument("--silent", action="store_true")
        parser.add_argument("-n", "--node", type=decimal)
        parser.add_argument("-t", "--time", type=decimal, default=0, metavar="MINUTES")
        parser.add_argument("--telnet-binary", type=TelnetBinary, choices=list(TelnetBinary))
        opts = parser.parse_args(argv)
        if opts.launch == "":
            parser.error("drop path must not be empty")
        if opts.node is not None and not 1 <= opts.node <= 65535:
            parser.error("node must be 1 through 65535")
        if not 0 <= opts.time <= 1440:
            parser.error("time must be 0 through 1440 minutes")
        return cls(name=name, version=version, errors=errors, registry=registry,
                   log_file=log_file, notifications=notifications, encoding=encoding,
                   local=opts.launch is True, silent=opts.silent, node=opts.node,
                   drop=opts.launch if isinstance(opts.launch, str) else None,
                   max_time=timedelta(minutes=opts.time), telnet_binary=opts.telnet_binary)

    def __reduce__(self) -> Never:
        raise TypeError("a Door cannot be copied or pickled")

    @property
    def _active(self) -> _native.Session:
        if self._owner != (os.getpid(), get_ident()):
            raise OwnershipError("door requires the owning process and thread")
        if self._busy:
            raise OwnershipError("operation already in progress")
        if self._session is None:
            raise OwnershipError("door is not active")
        return self._session

    def __enter__(self) -> Self:
        if self._owner is not None:
            raise OwnershipError("door already entered")
        self._owner = (os.getpid(), get_ident())
        self._session = _native.Session(*self._config)
        return self

    def __exit__(self, typ: type[BaseException] | None, exc: BaseException | None,
                 tb: TracebackType | None) -> None:
        try:
            self.close()
        except BaseException as cleanup:
            if exc is None:
                raise
            raise BaseExceptionGroup("application and shutdown", [exc, cleanup]) from None

    def _finish(self, hangup: bool) -> None:
        if self._busy:
            raise OwnershipError("operation already in progress")
        if self._session is not None:
            try:
                self._session.close(hangup)
            except OwnershipError:
                raise
            except BaseException:
                self._session = None
                raise
            self._session = None

    def close(self) -> None:
        """Return to the BBS, keeping the caller connected."""
        self._finish(False)

    def hangup(self) -> None:
        """End the caller's connection and close this door."""
        self._finish(True)

    def poll(self) -> None:
        """Service the cooperative kernel during computation."""
        self._active.poll()

    @property
    def user(self) -> User:
        """Frozen caller snapshot, including the optional opaque byte ID."""
        name, alias, location, security, raw, uid = self._active.user()
        return User(name, alias, location, security, bytes(raw),
                    None if uid is None else bytes(uid))

    def print(self, text: str) -> None:
        """Display literal text on both screens."""
        self._active.display(text)

    def println(self, text: str = "") -> None:
        """Display literal text followed by CR LF."""
        self.print(text + "\r\n")

    @property
    def system(self) -> SystemInfo:
        """Snapshot of the BBS name, operator and node number."""
        return SystemInfo(*self._active.system())

    @property
    def terminal(self) -> Terminal:
        """Snapshot of the screen size, capabilities and wire encoding."""
        columns, rows, ansi, rip, utf8 = self._active.terminal()
        return Terminal(columns, rows, ansi, rip, Encoding.UTF8 if utf8 else Encoding.CP437)

    @property
    def connection(self) -> Connection:
        """Current local, connected or disconnected state."""
        return Connection(self._active.connection())

    @property
    def time_remaining(self) -> timedelta | TimeRemaining:
        """Whole-minute balance or TimeRemaining.AT_MAXIMUM. Assign a timedelta."""
        seconds = self._active.remaining()
        return TimeRemaining.AT_MAXIMUM if seconds is None else timedelta(seconds=seconds)

    @time_remaining.setter
    def time_remaining(self, duration: timedelta) -> None:
        minutes = _units("time_remaining", duration, timedelta(minutes=1), 32767)
        self._active.set_remaining(minutes * 60)

    @property
    def inactivity(self) -> Inactivity:
        """Timeout and advance warning as whole-second durations. Zero disables each."""
        timeout, warning = self._active.inactivity()
        return Inactivity(timedelta(seconds=timeout), timedelta(seconds=warning))

    @inactivity.setter
    def inactivity(self, policy: Inactivity) -> None:
        if not isinstance(policy, Inactivity):
            raise TypeError("inactivity must be an Inactivity")
        self._active.set_inactivity(
            _units("inactivity.timeout", policy.timeout, timedelta(seconds=1), 32767),
            _units("inactivity.warning", policy.warning, timedelta(seconds=1), 32767),
        )

    def write_encoded(self, data: bytes, to: Destination = Destination.BOTH) -> None:
        """Display counted CP437, including NUL."""
        if not isinstance(data, bytes):
            raise TypeError("data must be bytes")
        self._active.display_bytes(data, Destination(to).value, False)

    def write_emulated(self, data: bytes, to: Destination = Destination.BOTH) -> None:
        """Interpret a trusted display stream."""
        if not isinstance(data, bytes):
            raise TypeError("data must be bytes")
        self._active.display_bytes(data, Destination(to).value, True)

    def send_file(self, path: Path) -> None:
        """Display a file, selecting a suitable extension when omitted."""
        self._active.send_file(path)

    @property
    def cursor(self) -> tuple[int, int]:
        """Zero-based row and column in the active window."""
        return self._active.cursor()

    def set_cursor(self, row: int, column: int) -> None:
        """Move to a zero-based row and column within the active window."""
        self._active.set_cursor(_number("row", row, 0, 65535), _number("column", column, 0, 65535))

    def cell(self, row: int, column: int) -> Cell:
        """Read a zero-based screen position without moving the cursor."""
        return Cell(*self._active.cell(
            _number("row", row, 0, 65535), _number("column", column, 0, 65535)
        ))

    def set_attribute(self, attribute: int) -> None:
        """Set the display attribute byte for subsequent output."""
        self._active.set_attribute(_number("attribute", attribute, 0, 255))

    def set_color(self, foreground: Color, background: Color) -> None:
        """Select foreground and background colors for subsequent output."""
        for name, value in (("foreground", foreground), ("background", background)):
            if not isinstance(value, Color):
                _number(name, value, 0, 15)
        self.set_attribute(Color(foreground) | (Color(background) << 4))

    def clear_screen(self) -> None:
        """Clear the active screen and home the cursor."""
        self._active.clear_screen()

    def clear_line(self) -> None:
        """Erase from the cursor through the end of the line."""
        self._active.clear_line()

    def draw_box(self, rect: Rect) -> None:
        """Draw a box with inclusive edges in the first 80 columns and 25 rows."""
        self._active.draw_box(_checked_rect(rect))

    def scroll(self, rect: Rect, distance: int) -> None:
        """Scroll an inclusive rectangle up by positive rows or down by negative rows."""
        self._active.scroll(_checked_rect(rect), _number("distance", distance, -32768, 32767))

    def save_screen(self) -> SavedScreen:
        """Capture the screen for later restoration in this session."""
        return self._active.save_screen()

    def restore_screen(self, screen: SavedScreen) -> None:
        """Restore a saved screen from this session at the same dimensions."""
        self._active.restore_screen(screen)

    def reset_inactivity(self) -> None:
        """Restart the caller inactivity timer after meaningful activity."""
        self._active.reset_inactivity()

    def key_pending(self) -> bool:
        """Return whether input is pending, including an incomplete character."""
        return self._active.key_pending()

    def clear_input(self) -> None:
        """Discard both queued input and partially decoded characters."""
        self._active.clear_input()
        self._after_cr.clear()

    @contextmanager
    def _operation(self) -> Iterator[_native.Session]:
        session = self._active
        self._busy = True
        try:
            yield session
        finally:
            self._busy = False

    def sleep(self, duration: timedelta) -> None:
        """Service the caller during a finite, nonnegative delay."""
        if not isinstance(duration, timedelta):
            raise TypeError("duration must be a timedelta")
        with self._operation() as session:
            for ms in _slices(duration):
                session.sleep(ms)

    @overload
    def read_event(self, timeout: None = None) -> InputEvent: ...

    @overload
    def read_event(self, timeout: timedelta) -> InputEvent | None: ...

    def read_event(self, timeout: timedelta | None = None) -> InputEvent | None:
        """Return the next decoded event, or None when the wait expires."""
        with self._operation() as session:
            for ms in _slices(timeout):
                event = session.event(ms)
                while event is not None:
                    remote, kind, char, number = event
                    source = InputSource.REMOTE if remote else InputSource.LOCAL
                    if source in self._after_cr:
                        self._after_cr.remove(source)
                        if char == "\n":
                            # Timed reads resume with the remaining budget.
                            # A zero poll can still find another queued key.
                            event = session.event(0) if ms == 0 else None
                            continue
                    return InputEvent(source, Key(KeyKind(kind), char, number))
        return None

    @overload
    def read_key(self, timeout: None = None) -> Key: ...

    @overload
    def read_key(self, timeout: timedelta) -> Key | None: ...

    def read_key(self, timeout: timedelta | None = None) -> Key | None:
        """Wait for a key. Only a finite timeout can return None."""
        event = self.read_event(timeout)
        return None if event is None else event.key

    def answer(self, choices: str) -> str:
        """Match a printable ASCII choice without echo, ignoring case."""
        if not choices or not choices.isascii() or not choices.isprintable():
            raise ValueError("expected printable ASCII choices")
        while True:
            key = self.read_key()
            if key.char and key.char.isascii():
                index = choices.lower().find(key.char.lower())
                if index >= 0:
                    return choices[index]

    def read_line(self, max_bytes: int) -> str:
        """Echo and edit up to max_bytes on the wire. CR, LF and CRLF end a line."""
        _number("max_bytes", max_bytes, 1, 65534)
        encoding = self.terminal.encoding
        line: list[str] = []
        size = 0
        while True:
            event = self.read_event()
            key = event.key
            char = key.char
            if char in ("\r", "\n"):
                if char == "\r":
                    self._after_cr.add(event.source)
                self.println()
                return "".join(line)
            if char in ("\b", "\x7f") or key.kind is KeyKind.DELETE:
                if line:
                    size -= len(line.pop().encode(encoding))
                    self.print("\b \b")
            elif char and char.isprintable():
                width = len(char.encode(encoding))
                if size + width <= max_bytes:
                    self.print(char)
                    line.append(char)
                    size += width

    def log(self, message: str) -> None:
        """Append a line to the configured log file and flush it."""
        self._active.log(message)

    def menu(self, path: Path, choices: str) -> str | None:
        """Display a menu and read a choice. Return None if the file cannot open."""
        choice = self._active.menu(path, choices)
        if choice is not None:
            self._after_cr.clear()
        return choice

    def page_sysop(self) -> None:
        """Prompt the caller for a reason and request an operator page."""
        self._active.page_sysop()
        self._after_cr.clear()

    def drain_notifications(self) -> list[Notification]:
        """Collect pending notifications. Display intercepted warnings yourself."""
        return [Notification(NotificationKind(kind), msg, count)
                for kind, msg, count in self._active.drain()]

    def with_reservation(self, name: str, work: Callable[[], _T],
                         timeout: timedelta = timedelta()) -> _T:
        """Call work synchronously under a named ticket, with no door calls.

        Finish all protected I/O before returning. A returned coroutine or
        generator would run after the reservation has been released.
        """
        result: _T
        errors: list[BaseException] = []

        def invoke() -> None:
            nonlocal result
            try:
                result = work()
            except BaseException as exc:
                errors.append(exc)

        with self._operation() as session:
            try:
                session.reserve(name, _milliseconds(timeout), invoke)
            except BaseException as cleanup:
                if errors:
                    raise BaseExceptionGroup("reservation", [*errors, cleanup]) from None
                raise
        if errors:
            raise errors[0]
        return result

    def suppress_unsolicited_output(self) -> _Suppression:
        """Defer warnings and chat across a binary exchange on the owner thread."""
        return _Suppression(self)

    @property
    def telnet_binary(self) -> TelnetStatus | None:
        """Effective Telnet BINARY directions and source, or None outside Telnet."""
        status = self._active.telnet()
        return None if status is None else TelnetStatus(TelnetBinary(status[0]), status[1])

    def read_raw(self, size: int, timeout: timedelta | None = None) -> bytes:
        """Read up to size remote bytes (at most 64 KiB per call)."""
        _number("size", size, 0, sys.maxsize)
        with self._operation() as session:
            for ms in _slices(timeout):
                try:
                    data = session.read_raw(size, ms)
                    if data:
                        self._after_cr.discard(InputSource.REMOTE)
                    return data
                except TimeoutError:
                    pass
        raise TimeoutError("no remote byte available")

    def write_raw(self, data: bytes, timeout: timedelta | None = None) -> int:
        """Return accepted source bytes or raise SendError with retry progress."""
        if not isinstance(data, bytes):
            raise TypeError("data must be bytes")
        accepted = 0
        with self._operation() as session:
            for ms in _slices(timeout):
                if not data:
                    return 0
                count, cause = session.write_raw(data[accepted:], ms)
                accepted += count
                if cause is None:
                    return accepted
                if not isinstance(cause, TimeoutError):
                    raise SendError(accepted, data[accepted:]) from cause
        raise SendError(accepted, data[accepted:]) from TimeoutError("send timed out")


class _Suppression(AbstractContextManager[None], ContextDecorator):
    """One scope. Reject invalid exits before consuming the owner's token."""

    def __init__(self, door: Door) -> None:
        self._door = door
        self._token = object()
        self._entered = False

    def _recreate_cm(self) -> _Suppression:
        # ContextDecorator needs a fresh token on every decorated call.
        return _Suppression(self._door)

    def __enter__(self) -> None:
        if self._entered:
            raise OwnershipError("suppression context already entered")
        with self._door._operation() as session:
            if not self._door._scopes:
                session.suppress(True)
            self._door._scopes.append(self._token)
            self._entered = True

    def __exit__(self, typ: type[BaseException] | None, exc: BaseException | None,
                 tb: TracebackType | None) -> None:
        try:
            with self._door._operation() as session:
                scopes = self._door._scopes
                if self._token not in scopes:
                    raise OwnershipError("suppression context is not active")
                if scopes[-1] is not self._token:
                    scopes.remove(self._token)
                    raise OwnershipError("suppression contexts exited out of order")
                scopes.pop()
                if not scopes:
                    session.suppress(False)
        except BaseException as cleanup:
            if exc is None:
                raise
            raise BaseExceptionGroup("output restoration", [exc, cleanup]) from None
