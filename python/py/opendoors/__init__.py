"""Write a BBS door in a dedicated process using one OpenDoors session."""
from __future__ import annotations

import argparse
from collections.abc import Callable, Iterator, Sequence
from contextlib import contextmanager
from dataclasses import dataclass
from datetime import timedelta
from enum import IntEnum, StrEnum
import os
import sys
from threading import get_ident
from types import TracebackType
from typing import NamedTuple, Never, Self, TypeVar
from time import monotonic_ns

from . import _native
from ._native import (
    SavedScreen as SavedScreen,
    DoorError as DoorError, OwnershipError as OwnershipError,
    InitializationError as InitializationError, SessionEnded as SessionEnded,
    Disconnected as Disconnected, TimeExpired as TimeExpired,
    Unsupported as Unsupported, NativeError as NativeError,
)

Path = str | os.PathLike[str]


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


def _number(value: int, low: int, high: int) -> int:
    if type(value) is not int:
        raise TypeError("expected an integer")
    if not low <= value <= high:
        raise ValueError(f"expected {low} through {high}")
    return value


def _units(duration: timedelta, unit: timedelta, maximum: int) -> int:
    count, remainder = divmod(duration, unit)
    if remainder:
        raise ValueError(f"expected whole multiples of {unit}")
    return _number(count, 0, maximum)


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

    def _checked(self) -> Self:
        for edge in self:
            _number(edge, 0, 65535)
        return self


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
    ms, remainder = divmod(duration, timedelta(milliseconds=1))
    if ms < 0:
        raise ValueError("negative duration")
    return _number(ms + int(bool(remainder)), 0, 4294967294)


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
    """Configure a door. Enter the context once on its owning thread."""

    def __init__(self, *, name: str = "Door", version: str = "", local: bool = False,
                 silent: bool = False, drop: Path | None = None, node: int | None = None,
                 max_time: timedelta = timedelta(), errors: str = "strict",
                 encoding: Encoding | None = None, telnet_binary: TelnetBinary | None = None,
                 log_file: Path | None = None, registry: Path | None = None,
                 notifications: bool = False) -> None:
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
            args.extend(("--node", str(_number(node, 1, 65535))))
        args.extend(("--time", str(_units(max_time, timedelta(minutes=1), 1440))))
        if telnet_binary is not None:
            args.extend(("--telnet-binary", TelnetBinary(telnet_binary).value))
        utf8 = None if encoding is None else Encoding(encoding) == Encoding.UTF8
        self._config = (name, version, args, errors == "replace", utf8,
                        log_file, registry, notifications)
        self._session: _native.Session | None = None
        self._busy = False
        self._scopes: list[object] = []
        self._owner: tuple[int, int] | None = None

    @classmethod
    def from_args(cls, argv: Sequence[str] | None = None, *, name: str = "Door",
                  version: str = "", errors: str = "strict", registry: Path | None = None,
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
        return SystemInfo(*self._active.system())

    @property
    def terminal(self) -> Terminal:
        columns, rows, ansi, rip, utf8 = self._active.terminal()
        return Terminal(columns, rows, ansi, rip, Encoding.UTF8 if utf8 else Encoding.CP437)

    @property
    def connection(self) -> Connection:
        return Connection(self._active.connection())

    @property
    def time_remaining(self) -> timedelta | TimeRemaining:
        seconds = self._active.remaining()
        return TimeRemaining.AT_MAXIMUM if seconds is None else timedelta(seconds=seconds)

    @time_remaining.setter
    def time_remaining(self, duration: timedelta) -> None:
        self._active.set_remaining(_units(duration, timedelta(minutes=1), 32767) * 60)

    @property
    def inactivity(self) -> Inactivity:
        timeout, warning = self._active.inactivity()
        return Inactivity(timedelta(seconds=timeout), timedelta(seconds=warning))

    @inactivity.setter
    def inactivity(self, policy: Inactivity) -> None:
        self._active.set_inactivity(_units(policy.timeout, timedelta(seconds=1), 32767),
                                    _units(policy.warning, timedelta(seconds=1), 32767))

    def write_encoded(self, data: bytes, to: Destination = Destination.BOTH) -> None:
        """Display counted CP437, including NUL."""
        if not isinstance(data, bytes):
            raise TypeError("expected bytes")
        self._active.display_bytes(data, Destination(to).value, False)

    def write_emulated(self, data: bytes, to: Destination = Destination.BOTH) -> None:
        """Interpret a trusted display stream."""
        if not isinstance(data, bytes):
            raise TypeError("expected bytes")
        self._active.display_bytes(data, Destination(to).value, True)

    def send_file(self, path: Path) -> None:
        self._active.send_file(path)

    @property
    def cursor(self) -> tuple[int, int]:
        """Zero-based row and column in the active window."""
        return self._active.cursor()

    def set_cursor(self, row: int, column: int) -> None:
        self._active.set_cursor(_number(row, 0, 65535), _number(column, 0, 65535))

    def cell(self, row: int, column: int) -> Cell:
        return Cell(*self._active.cell(_number(row, 0, 65535), _number(column, 0, 65535)))

    def set_attribute(self, attribute: int) -> None:
        self._active.set_attribute(_number(attribute, 0, 255))

    def set_color(self, foreground: Color, background: Color) -> None:
        self.set_attribute(Color(foreground) | (Color(background) << 4))

    def clear_screen(self) -> None:
        self._active.clear_screen()

    def clear_line(self) -> None:
        self._active.clear_line()

    def draw_box(self, rect: Rect) -> None:
        self._active.draw_box(rect._checked())

    def scroll(self, rect: Rect, distance: int) -> None:
        self._active.scroll(rect._checked(), _number(distance, -32768, 32767))

    def save_screen(self) -> SavedScreen:
        return self._active.save_screen()

    def restore_screen(self, screen: SavedScreen) -> None:
        self._active.restore_screen(screen)

    def reset_inactivity(self) -> None:
        self._active.reset_inactivity()

    def key_pending(self) -> bool:
        return self._active.key_pending()

    def clear_input(self) -> None:
        self._active.clear_input()

    @contextmanager
    def _operation(self) -> Iterator[_native.Session]:
        session = self._active
        self._busy = True
        try:
            yield session
        finally:
            self._busy = False

    def sleep(self, duration: timedelta) -> None:
        with self._operation() as session:
            for ms in _slices(duration):
                session.sleep(ms)

    def read_event(self, timeout: timedelta | None = None) -> InputEvent | None:
        """Return the next decoded event, or None when the wait expires."""
        with self._operation() as session:
            for ms in _slices(timeout):
                event = session.event(ms)
                if event is not None:
                    remote, kind, char, number = event
                    source = InputSource.REMOTE if remote else InputSource.LOCAL
                    return InputEvent(source, Key(KeyKind(kind), char, number))
        return None

    def read_key(self, timeout: timedelta | None = None) -> Key | None:
        event = self.read_event(timeout)
        return None if event is None else event.key

    def answer(self, choices: str) -> str:
        """Match a printable ASCII choice without echo, ignoring case."""
        if not choices or not choices.isascii() or not choices.isprintable():
            raise ValueError("expected printable ASCII choices")
        while True:
            key = self.read_key()
            if key and key.char and key.char.isascii():
                index = choices.lower().find(key.char.lower())
                if index >= 0:
                    return choices[index]

    def read_line(self, max_bytes: int) -> str:
        """Echo and edit a line with a limit in encoded wire bytes."""
        _number(max_bytes, 1, 65534)
        encoding = self.terminal.encoding
        line: list[str] = []
        size = 0
        while True:
            key = self.read_key()
            if key is None:
                continue
            char = key.char
            if char in ("\r", "\n"):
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
        self._active.log(message)

    def menu(self, path: Path, choices: str) -> str | None:
        return self._active.menu(path, choices)

    def page_sysop(self) -> None:
        self._active.page_sysop()

    def drain_notifications(self) -> list[Notification]:
        """Collect pending notifications. Display intercepted warnings yourself."""
        return [Notification(NotificationKind(kind), msg, count)
                for kind, msg, count in self._active.drain()]

    def with_reservation(self, name: str, work: Callable[[], _T],
                         timeout: timedelta = timedelta()) -> _T:
        """Run short file operations under a named ticket. No door calls inside."""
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

    @contextmanager
    def suppress_unsolicited_output(self) -> Iterator[None]:
        """Defer native warnings and chat across the whole binary exchange."""
        session = self._active
        token = object()
        if not self._scopes:
            session.suppress(True)
        self._scopes.append(token)
        original = None
        try:
            yield
        except BaseException as exc:
            original = exc
            raise
        finally:
            try:
                if self._scopes[-1] is not token:
                    self._scopes.remove(token)
                    raise OwnershipError("suppression contexts exited out of order")
                self._scopes.pop()
                if not self._scopes:
                    session.suppress(False)
            except BaseException as cleanup:
                if original is not None:
                    raise BaseExceptionGroup("output restoration", [original, cleanup]) from None
                raise

    @property
    def telnet_binary(self) -> TelnetStatus | None:
        status = self._active.telnet()
        return None if status is None else TelnetStatus(TelnetBinary(status[0]), status[1])

    def read_raw(self, size: int, timeout: timedelta | None = None) -> bytes:
        """Read up to size remote bytes (at most 64 KiB per call)."""
        _number(size, 0, sys.maxsize)
        with self._operation() as session:
            for ms in _slices(timeout):
                try:
                    return session.read_raw(size, ms)
                except TimeoutError:
                    pass
        raise TimeoutError("no remote byte available")

    def write_raw(self, data: bytes, timeout: timedelta | None = None) -> int:
        """Return accepted source bytes or raise SendError with retry progress."""
        if not isinstance(data, bytes):
            raise TypeError("expected bytes")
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
