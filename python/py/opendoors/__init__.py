"""Write a BBS door in a dedicated process using one OpenDoors session."""
from __future__ import annotations

import argparse
import os
import sys
import unicodedata
from collections.abc import Callable, Iterator, Mapping, Sequence
from contextlib import AbstractContextManager, ContextDecorator, contextmanager
from dataclasses import dataclass, field
from datetime import timedelta
from enum import Enum, IntEnum, StrEnum
from pathlib import Path as FilePath
from socket import socket as Socket
from threading import get_ident
from time import monotonic_ns
from types import TracebackType
from typing import (
    TYPE_CHECKING, Any, BinaryIO, Generic, Literal, NamedTuple, Never, Self,
    TypedDict, TypeVar, Unpack, overload,
)

from . import _native
from ._native import (
    SavedScreen as SavedScreen, LocalScreen as LocalScreen,
    ChatControl as ChatControl, SectionNotFound as SectionNotFound,
    API_REVISION as API_REVISION, HEADER_VERSION as HEADER_VERSION, USAGE as USAGE, PersonalityContext as PersonalityContext,
    InvalidInput as InvalidInput, DoorError as DoorError, OwnershipError as OwnershipError,
    InitializationError as InitializationError, SessionEnded as SessionEnded,
    Disconnected as Disconnected, TimeExpired as TimeExpired,
    Unsupported as Unsupported, NativeError as NativeError,
)

__all__ = [
    "AsyncDoor", "Bitmap", "BitmapEvent", "Border", "ByteEvent", "Cell", "ChatControl", "ChatDecision",
    "Color", "ColorMarkup", "ColorWord", "CommMethod", "Communications", "ConfigKeyword",
    "Connection", "ConsolePersonality", "CustomLine", "CustomLogin", "Destination",
    "Disconnected", "DisplayStyle", "Door", "DoorError", "DropFileError", "DropIssue", "DropFileFormat", "DropFileInfo", "DropRecord", "DropSource", "DropTransport", "LaunchInfo", "InvalidInput",
    "EditAction", "EditedField", "EditedText", "Encoding", "EventStatus", "ExitInfo", "ExitLevels",
    "WritebackInfo", "WritebackIssue", "writeback_info",
    "ExitReason", "TimeSource", "TimeBudget", "exit_info", "writeback_error", "add_arguments", "fit_text", "is_stream_socket",
    "EofPolicy", "ExitPolicy", "Feature", "FieldOptions", "FifoTrigger", "FileDisplay", "FlowControl",
    "ChoicePage", "Pager", "Geometry", "SizeSource", "Graphics", "GraphicsMode", "HEADER_VERSION", "API_REVISION", "Selection", "Inactivity", "InitializationError", "InputEvent", "InputMode", "TimedInput",
    "InputSource", "Key", "KeyKind", "LaunchOverrides", "LaunchSettings", "LegacySettings", "LineSettings",
    "ListingColors", "Canvas", "CanvasCapabilities", "CanvasMode", "Glyph", "LocalScreen", "LocalTerminal", "LogMessage", "MenuAction", "MenuResult", "MissingFile",
    "MouseButtons", "MultilineOptions", "NativeError", "Notification", "NotificationKind",
    "OperatorKey", "OperatorKeys", "OwnershipError", "PageKeys", "PagePolicy", "Paging",
    "Personality", "PersonalityContext", "PersonalityEvent", "Popup", "PopupMenu", "PopupResult",
    "ProgramInfo", "Prompt", "Rect", "Reservation", "FileLock", "SavedScreen", "Secret", "SectionNotFound",
    "SendError", "SerialOptions", "SessionEnded", "SessionPolicy", "StatusLine", "SystemInfo",
    "TelnetBinary", "TelnetStatus", "Terminal", "TextFormat", "TimeExpired", "TimeRemaining",
    "Unsupported", "USAGE", "User", "WindowIcon", "WindowOptions", "WindowShow", "WindowStyle",
    "split_command_line",
]

# Keep the native exception identity and its picklable (operation, code) args.
# The extension stub declares these read-only properties for type checkers.
if not TYPE_CHECKING:
    NativeError.operation = property(lambda exc: exc.args[0], doc="Failed operation.")
    NativeError.code = property(lambda exc: exc.args[1], doc="OpenDoors error code.")

Path = str | os.PathLike[str]
_ErrorPolicy = Literal["strict", "replace"]


class Encoding(StrEnum):
    CP437 = "cp437"
    UTF8 = "utf-8"

    def encode_text(self, text: str, *, replacement: bytes | None = None) -> bytes:
        """Encode strictly, or replace unmapped characters with one byte or b""."""
        if replacement is not None:
            if not isinstance(replacement, bytes):
                raise TypeError("replacement must be bytes")
            if len(replacement) > 1:
                raise ValueError("replacement must contain at most one byte")
        return _native.encode(self, text, replacement)

    def decode_bytes(self, data: bytes) -> str:
        """Decode strictly using the OpenDoors character table."""
        return _native.decode(self, data)


class GraphicsMode(StrEnum):
    """Override ANSI, AVATAR and RIP together for the session."""
    OFF = "off"
    ANSI = "ansi"
    AVATAR = "avatar"
    RIP = "rip"


class TelnetBinary(StrEnum):
    NONE = "none"
    RECEIVE = "rx"
    TRANSMIT = "tx"
    BOTH = "both"


def _literal_attribute(fg: Color | None, bg: Color) -> int | None:
    if fg is None:
        if bg != Color.BLACK:
            raise ValueError("a background requires a foreground")
        return None
    for name, value in (("fg", fg), ("bg", bg)):
        if not isinstance(value, Color):
            _number(name, value, 0, 15)
    return int(fg) | (int(bg) << 4)


def _cancel_scalar(cancel: int | str) -> int:
    if isinstance(cancel, str):
        if len(cancel) != 1:
            raise ValueError("cancel must be one Unicode character")
        cancel = ord(cancel)
    scalar = _number("cancel", cancel, 0, 0x10FFFF)
    if 0xD800 <= scalar <= 0xDFFF:
        raise ValueError("cancel must be a Unicode scalar")
    return scalar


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


class Glyph(NamedTuple):
    """One printable character with a classic fallback and palette indices."""

    character: str
    width: int = 1
    attribute: int = 7
    foreground: int = 7
    background: int = 0


class CanvasMode(NamedTuple):
    """Opt into Unicode, palette colors and wide glyphs independently."""

    utf8: bool = False
    indexed: bool = False
    wide: bool = False


class CanvasCapabilities(NamedTuple):
    """Effective palette and glyph support for this presentation."""

    unicode: bool
    indexed: bool
    wide: bool
    bmp_only: bool


class Canvas:
    """An independently allocated grid. Use as a context manager or call close."""

    def __init__(self, columns: int, rows: int) -> None:
        self._grid = _native.Canvas(_number("columns", columns, 1, 65535),
                                    _number("rows", rows, 1, 65535))

    def __enter__(self) -> Self:
        return self

    def __exit__(self, *exc: object) -> None:
        self.close()

    def close(self) -> None:
        """Release the grid and both destination caches."""
        self._grid.close()

    def put(self, column: int, row: int, glyph: Glyph) -> None:
        """Set one glyph at zero-based coordinates."""
        self._grid.put(_number("column", column, 0, 65534),
                       _number("row", row, 0, 65534), glyph)

    def invalidate(self, target: Destination) -> None:
        """Force the next presentation to repaint one destination."""
        self._grid.invalidate(target.value)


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


@dataclass(frozen=True, slots=True)
class TimedInput:
    event: InputEvent
    arrival: timedelta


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


@dataclass(frozen=True, slots=True, repr=False)
class Secret(Generic[_T]):
    """Keep legacy passwords and checksums out of ordinary display."""

    _value: _T

    def expose(self) -> _T:
        """Return the enclosed value. Do not log it."""
        return self._value

    def __repr__(self) -> str:
        return "Secret([redacted])"


def split_command_line(command: bytes) -> list[bytes]:
    """Split a native command before initialization, including argument zero."""
    return _native.split_command_line(command)


class EventStatus(StrEnum):
    DELETED = "Deleted"
    ENABLED = "Enabled"
    DISABLED = "Disabled"


class EofPolicy(StrEnum):
    CONNECTION_DEFAULT = "connection_default"
    DISCONNECT = "disconnect"


class DropIssue(StrEnum):
    MISSING = "Missing"
    AMBIGUOUS = "Ambiguous"
    MISMATCH = "Mismatch"
    INVALID = "Invalid"
    IO = "Io"


class DropFileError(ValueError):
    """Inspection failed before startup."""

    def __init__(self, kind: str, detail: str, path: FilePath | None = None, errno: int | None = None) -> None:
        self.path, self.errno = path, errno
        self.kind = DropIssue(kind)
        self.detail = detail
        super().__init__(detail)


class DropFileFormat(StrEnum):
    DOR_INFO = "DorInfo"
    EXIT_INFO = "ExitInfo"
    REMOTE_ACCESS1 = "RemoteAccess1"
    REMOTE_ACCESS2 = "RemoteAccess2"
    QUICK_BBS275 = "QuickBbs275"
    CHAIN = "Chain"
    SPITFIRE = "Spitfire"
    CALL_INFO = "CallInfo"
    GAP = "Gap"
    DOOR_WAY = "DoorWay"
    WILDCAT = "Wildcat"
    TRI_BBS = "TriBbs"
    DOOR32 = "Door32"
    BBS_DEV = "BbsDev"
    DOOR_DROP = "DoorDrop"
    CUSTOM = "Custom"
    NONE = "None"


class CommMethod(StrEnum):
    LOCAL = "Local"
    FOSSIL = "Fossil"
    INTERNAL = "Internal"
    WIN32 = "Win32"
    DOOR32 = "Door32"
    SOCKET = "Socket"
    STDIO = "Stdio"


class FifoTrigger(StrEnum):
    DEFAULT = "Default"
    ONE = "One"
    FOUR = "Four"
    EIGHT = "Eight"
    FOURTEEN = "Fourteen"


class FlowControl(StrEnum):
    DEFAULT = "Default"
    RTS_CTS = "RtsCts"
    NONE = "None"


class Feature(StrEnum):
    DROP_FILES = "DropFiles"
    CARRIER_DETECTION = "CarrierDetection"
    TIME_LIMIT = "TimeLimit"
    LOCAL_OVERRIDE = "LocalOverride"
    DRIVER_RATE = "DriverRate"
    LOCAL_INPUT = "LocalInput"
    OPERATOR_KEYS = "OperatorKeys"
    DTR_SCRIPT = "DtrScript"
    NAME_PROMPT = "NamePrompt"


class PagePolicy(StrEnum):
    NEVER = "Never"
    ALWAYS = "Always"
    HOURS = "Hours"


class StatusLine(StrEnum):
    NORMAL = "Normal"
    ALTERNATE1 = "Alternate1"
    ALTERNATE2 = "Alternate2"
    ALTERNATE3 = "Alternate3"
    ALTERNATE4 = "Alternate4"
    ALTERNATE5 = "Alternate5"
    ALTERNATE6 = "Alternate6"
    ALTERNATE7 = "Alternate7"
    HIDDEN = "Hidden"


class WindowShow(StrEnum):
    DEFAULT = "Default"
    MINIMIZED = "Minimized"


class WindowIcon(StrEnum):
    APPLICATION = "Application"
    INFORMATION = "Information"
    WARNING = "Warning"
    ERROR = "Error"
    QUESTION = "Question"
    SHIELD = "Shield"


class ColorWord(StrEnum):
    BLACK = "Black"
    BLUE = "Blue"
    GREEN = "Green"
    CYAN = "Cyan"
    RED = "Red"
    MAGENTA = "Magenta"
    YELLOW = "Yellow"
    WHITE = "White"
    BROWN = "Brown"
    GREY = "Grey"
    BRIGHT = "Bright"
    FLASHING = "Flashing"


class EditAction(StrEnum):
    ACCEPTED = "Accepted"
    CANCELLED = "Cancelled"
    PREVIOUS = "Previous"
    NEXT = "Next"


class TextFormat(StrEnum):
    PARAGRAPHS = "Paragraphs"
    LINES = "Lines"
    NO_WORD_WRAP = "NoWordWrap"
    FTSC = "Ftsc"


class MenuAction(StrEnum):
    RESUME = "Resume"
    EXIT = "Exit"


class InputMode(StrEnum):
    NORMAL = "Normal"
    RAW_CONTROL = "RawControl"
    RAW = "Raw"
    CP437 = "Cp437"
    CP437_RAW_CONTROL = "Cp437RawControl"


class LogMessage(Enum):
    CARRIER_LOST = "CarrierLost"
    HANGUP = "Hangup"
    TIME_EXPIRED = "TimeExpired"
    INACTIVITY = "Inactivity"
    RETURN_TO_BBS = "ReturnToBbs"
    EXIT_CODE = "ExitCode"
    BEFORE_SHELL = "BeforeShell"
    AFTER_SHELL = "AfterShell"
    PAGING = "Paging"
    BEFORE_CHAT = "BeforeChat"
    AFTER_CHAT = "AfterChat"
    ENTRY = "Entry"
    CHAT_REASON = "ChatReason"
    EXIT = "Exit"


class Prompt(StrEnum):
    AFTER_CHAT = "AfterChat"
    AFTER_SHELL = "AfterShell"
    BEFORE_CHAT = "BeforeChat"
    BEFORE_SHELL = "BeforeShell"
    CHAT_REASON = "ChatReason"
    CONTINUE = "Continue"
    HANGING_UP = "HangingUp"
    EXITING = "Exiting"
    HELP = "Help"
    HELP2 = "Help2"
    INACTIVITY_WARNING = "InactivityWarning"
    INACTIVITY_TIMEOUT = "InactivityTimeout"
    NO_KEYBOARD = "NoKeyboard"
    NO_SYSOP = "NoSysop"
    NO_RESPONSE = "NoResponse"
    NO_TIME = "NoTime"
    OFFLINE = "Offline"
    PAGING = "Paging"
    PRESS_KEY = "PressKey"
    SENDING_RIP = "SendingRip"
    STATUS_TOP = "StatusTop"
    STATUS_CALLER = "StatusCaller"
    STATUS_BOTTOM = "StatusBottom"
    SYSOP_NEXT = "SysopNext"
    TIME_LEFT = "TimeLeft"
    TIME_WARNING = "TimeWarning"
    WANT_CHAT = "WantChat"

    @staticmethod
    def day(index: int) -> tuple[str, int]:
        """Select Sunday (0) through Saturday (6)."""
        return ("Day", _number("day", index, 0, 6))

    @staticmethod
    def month(index: int) -> tuple[str, int]:
        """Select January (1) through December (12)."""
        return ("Month", _number("month", index, 1, 12))

    @staticmethod
    def log(message: LogMessage) -> LogMessage:
        """Select an activity log template."""
        return LogMessage(message)


_Prompt = Prompt | LogMessage | tuple[str, int]


class ChatDecision(StrEnum):
    ENTER = "Enter"
    CANCEL = "Cancel"


class MissingFile(StrEnum):
    CONTINUE = "Continue"
    LOCAL = "Local"


class Personality(StrEnum):
    STANDARD = "STANDARD"
    ONE_ROW = "OD_ONEROW"
    REMOTE_ACCESS = "REMOTEACCESS"
    WILDCAT = "WILDCAT"
    PC_BOARD = "PCBOARD"


class PersonalityEvent(StrEnum):
    DISPLAY = "Display"
    UPDATE = "Update"
    HOTKEY = "Hotkey"
    INITIALIZE = "Initialize"
    DEINITIALIZE = "Deinitialize"


class MenuResult(StrEnum):
    MISSING = "Missing"
    DISPLAYED = "Displayed"


class PopupResult(StrEnum):
    CANCELLED = "Cancelled"
    LEFT = "Left"
    RIGHT = "Right"


class ConfigKeyword(StrEnum):
    NODE = "Node"
    BBS_DIR = "BBSDir"
    DOOR_DIR = "DoorDir"
    LOG_FILE_NAME = "LogFileName"
    DISABLE_LOGGING = "DisableLogging"
    SUNDAY_PAGING_HOURS = "SundayPagingHours"
    MONDAY_PAGING_HOURS = "MondayPagingHours"
    TUESDAY_PAGING_HOURS = "TuesdayPagingHours"
    WEDNESDAY_PAGING_HOURS = "WednesdayPagingHours"
    THURSDAY_PAGING_HOURS = "ThursdayPagingHours"
    FRIDAY_PAGING_HOURS = "FridayPagingHours"
    SATURDAY_PAGING_HOURS = "SaturdayPagingHours"
    MAXIMUM_DOOR_TIME = "MaximumDoorTime"
    SYSOP_NAME = "SysopName"
    SYSTEM_NAME = "SystemName"
    SWAPPING_DISABLE = "SwappingDisable"
    SWAPPING_DIR = "SwappingDir"
    SWAPPING_NO_EMS = "SwappingNoEMS"
    LOCKED_BPS = "LockedBPS"
    SERIAL_PORT = "SerialPort"
    CUSTOM_FILE_NAME = "CustomFileName"
    CUSTOM_FILE_LINE = "CustomFileLine"
    INACTIVITY_TIMEOUT = "InactivityTimeout"
    PAGE_DURATION = "PageDuration"
    CHAT_USER_COLOR = "ChatUserColour"
    CHAT_SYSOP_COLOR = "ChatSysopColour"
    FILE_LIST_TITLE_COLOR = "FileListTitleColour"
    FILE_LIST_NAME_COLOR = "FileListNameColour"
    FILE_LIST_SIZE_COLOR = "FileListSizeColour"
    FILE_LIST_DESCRIPTION_COLOR = "FileListDescriptionColour"
    FILE_LIST_OFFLINE_COLOR = "FileListOfflineColour"
    PERSONALITY = "Personality"
    NO_FOSSIL = "NoFossil"
    PORT_ADDRESS = "PortAddress"
    PORT_IRQ = "PortIRQ"
    RECEIVE_BUFFER = "ReceiveBuffer"
    TRANSMIT_BUFFER = "TransmitBuffer"
    PAGE_PROMPT_COLOR = "PagePromptColour"
    LOCAL_MODE = "LocalMode"
    POPUP_MENU_TITLE_COLOR = "PopupMenuTitleColour"
    POPUP_MENU_BORDER_COLOR = "PopupMenuBorderColour"
    POPUP_MENU_TEXT_COLOR = "PopupMenuTextColour"
    POPUP_MENU_KEY_COLOR = "PopupMenuKeyColour"
    POPUP_MENU_HIGHLIGHT_COLOR = "PopupMenuHighlightColour"
    POPUP_MENU_HIGH_KEY_COLOR = "PopupMenuHighKeyColour"
    NO_FIFO = "NoFIFO"
    FIFO_TRIGGER_SIZE = "FIFOTriggerSize"
    DISABLE_DTR = "DisableDTR"
    NO_DTR_DISABLE = "NoDTRDisable"

    def default_name(self) -> str:
        """Return the original spelling before configuration overrides."""
        return self.value


class CustomLine(StrEnum):
    IGNORE = "Ignore"
    COM_PORT = "ComPort"
    FOSSIL_PORT = "FossilPort"
    MODEM_BPS = "ModemBPS"
    LOCAL_MODE = "LocalMode"
    USER_NAME = "UserName"
    USER_FIRST_NAME = "UserFirstName"
    USER_LAST_NAME = "UserLastName"
    ALIAS = "Alias"
    HOURS_LEFT = "HoursLeft"
    MINUTES_LEFT = "MinutesLeft"
    SECONDS_LEFT = "SecondsLeft"
    ANSI = "ANSI"
    AVATAR = "AVATAR"
    PAGE_PAUSING = "PagePausing"
    SCREEN_LENGTH = "ScreenLength"
    SCREEN_CLEARING = "ScreenClearing"
    SECURITY = "Security"
    CITY = "City"
    NODE = "Node"
    SYSOP_NAME = "SysopName"
    SYSOP_FIRST_NAME = "SysopFirstName"
    SYSOP_LAST_NAME = "SysopLastName"
    SYSTEM_NAME = "SystemName"
    RIP = "RIP"

    def default_name(self) -> str:
        """Return the original spelling before configuration overrides."""
        return self.value


@dataclass(frozen=True, slots=True)
class User:
    @property
    def display_name(self) -> str:
        """The caller's alias or their name if the alias is empty."""
        return self.alias or self.name

    name: str
    alias: str
    location: str
    security: int
    name_bytes: bytes
    id: bytes | None
    password: Secret[bytes] = Secret(b"")
    data_phone: str = ""
    home_phone: str = ""
    last_time: str = ""
    last_date: str = ""
    attribute: int = 0
    flags: bytes = bytes(4)
    net_credit: int = 0
    account_credit: int = 0
    pending: int = 0
    messages: int = 0
    last_read: int = 0
    calls: int = 0
    uploads: int = 0
    downloads: int = 0
    upload_kb: int = 0
    download_kb: int = 0
    today_kb: int = 0
    minutes_used: int = 0
    screen_length: int = 0
    calls_since_password_change: int = 0
    attrib2: int = 0
    group: int = 0
    netmail_entered: bool = False
    echomail_entered: bool = False
    login_time: str = ""
    login_date: str = ""
    login_security: int = 0
    number: int = 0
    read_through: int = 0
    pages: int = 0
    download_limit_kb: int = 0
    created_at: str = ""
    login_password: Secret[bytes] = Secret(b"")
    wants_chat: bool = False
    ansi: bool = False
    minutes_deducted: int = 0
    menu_stack: tuple[str, ...] = ("",) * 50
    menu_depth: int = 0
    comment: str = ""
    first_call: str = ""
    combined_record: bytes = bytes(200)
    birthday: str = ""
    subscription_expiry_date: str = ""
    screen_width: int = 0
    language: int = 0
    date_format: int = 0
    forward_to: str = ""
    error_free: bool = False
    emsi_session: bool = False
    emsi_terminal: str = ""
    emsi_protocols: str = ""
    emsi_capabilities: str = ""
    emsi_requests: str = ""
    emsi_software: str = ""
    hold_attr1: int = 0
    hold_attr2: int = 0
    hold_len: int = 0
    chat_reason: str = ""
    call_sign: str = ""
    message_area: int = 0
    file_area: int = 0
    protocol: int = 0
    file_group: int = 0
    last_birthday_check: int = 0
    sex: int = 0
    xi_record: int = 0
    message_group: int = 0
    avatar: bool = False
    organization: str = ""
    address: tuple[str, ...] = ("",) * 3
    password_crc: Secret[int] = Secret(0)
    login_password_crc: Secret[int] = Secret(0)
    last_cost_menu: str = ""
    menu_cost: int = 0
    rip: bool = False
    rip_version: int = 0
    attrib3: int = 0
    expert: bool = False


@dataclass(frozen=True, slots=True)
class SystemInfo:
    name: str
    sysop: str
    node: int
    calls: int = 0
    last_caller: str = ""
    start_date: str = ""
    busy_per_hour: tuple[int, ...] = (0,) * 24
    busy_per_day: tuple[int, ...] = (0,) * 7
    sysop_next: bool = False
    last_handle: str = ""
    event_status: EventStatus | int = EventStatus.DELETED
    event_start_time: str = ""
    event_error_level: int = 0
    event_days: int = 0
    event_force: bool = False
    event_last_run: str = ""


@dataclass(slots=True)
class ChoicePage:
    """Numbered page of choices with absolute indices and PC attributes."""
    total: int
    size: int = 9
    first: int = 0
    label_attribute: int = 7
    prompt_attribute: int = 7
    previous: str = "[P]rev "
    next: str = "[N]ext "
    quit: str = "[Q]uit"


@dataclass(slots=True)
class Pager:
    """Count logical lines of CP437 text, including split CRLF."""
    rows: int
    lines: int = 0
    after_cr: bool = False


class SizeSource(IntEnum):
    ASSUMED = 0
    SUPPLIED = 1
    DETECTED = 2


@dataclass(frozen=True, slots=True)
class Geometry:
    columns: int
    rows: int
    page_length: int
    column_source: SizeSource
    row_source: SizeSource
    page_source: SizeSource

    def fits(self, columns: int, rows: int) -> bool:
        """Test a positive rectangle against the terminal, independent of page length."""
        return 0 < columns <= self.columns and 0 < rows <= self.rows


def is_stream_socket(handle: int) -> bool:
    """Probe a borrowed numeric handle before startup without adopting it."""
    return _native.is_stream_socket(_number("handle", handle, 0, 2 * sys.maxsize + 1))


def fit_text(text: str, cells: int, *, replacement: str | None = None) -> str:
    """Fit NFC text to CP437 cells, omitting or replacing unmappable characters."""
    byte = 0
    if replacement is not None:
        data = unicodedata.normalize("NFC", replacement).encode("cp437")
        if len(data) != 1 or data[0] < 32 or data[0] == 127:
            raise ValueError("replacement must be one printable CP437 character")
        byte = data[0]
    return _native.fit_text(unicodedata.normalize("NFC", text), max(0, cells), byte)


@dataclass(frozen=True, slots=True)
class Terminal:
    def fits(self, columns: int, rows: int) -> bool:
        """Whether a positive rectangle fits the configured viewport."""
        return 0 < columns <= self.columns and 0 < rows <= self.rows


    columns: int
    rows: int
    ansi: bool
    rip: bool
    encoding: Encoding
    avatar: bool = False
    rip_version: int = 0
    eight_bit: bool = False


@dataclass(frozen=True, slots=True)
class LaunchInfo:
    """Active format and locality with the source identity before projection."""

    format: DropFileFormat
    local: bool
    source_id: str
    source_number: str
    has_source_key: bool


class Selection(NamedTuple):
    """An absolute record selection or a request for the page starting at index."""

    index: int  # type: ignore[assignment]  # shadows tuple.index
    selected: bool

    def __bool__(self) -> bool:
        return self.selected


class DropTransport(StrEnum):
    UNKNOWN = ""
    LOCAL = "local"
    STDIO = "stdio"
    SERIAL = "serial"
    WIN_SERIAL = "winserial"
    SOCKET = "socket"
    TELNET = "telnet"
    HANDLE = "handle"
    UART = "uart"
    FOSSIL = "fossil"


@dataclass(frozen=True, slots=True)
class DropSource:
    """Saved fields. None distinguishes absence from zero or an empty string."""

    format: DropFileFormat
    encoding: Encoding
    path: Path
    name: str
    alias: str
    id: str
    number: str
    node: str
    connection: str
    endpoint: str
    minutes: str | None
    seconds: str | None
    deadline: str | None
    baud: str | None
    locked_baud: str | None
    port: str | None
    security: str | None
    columns: str | None
    rows: str | None
    bbs_name: str | None
    location: str | None
    ansi: bool | None
    avatar: bool | None
    rip: bool | None
    local_display: bool | None


@dataclass(frozen=True, slots=True)
class DropRecord:
    """Original source fields and the immutable record used at initialization."""

    path: Path
    format: DropFileFormat
    encoding: Encoding
    name: str
    alias: str
    name_bytes: bytes
    alias_bytes: bytes
    id: str
    number: str
    node: str
    connection: str
    endpoint: str
    _saved: _native.SavedCaller = field(repr=False, compare=False)

    def __post_init__(self) -> None:
        # A frozen dataclass still permits dataclasses.replace().
        if (self.path, self.format, self.encoding, self.name, self.alias, self.name_bytes,
                self.alias_bytes, self.id, self.number, self.node, self.connection,
                self.endpoint) != self._saved.fields():
            raise ValueError("use launch overrides to change an inspected caller")

    @property
    def transport(self) -> DropTransport:
        """The saved connection before launch overrides."""
        return DropTransport(self._saved.transport()[0])

    @property
    def handle(self) -> int | None:
        """An inherited handle, excluding local placeholders and COM ports."""
        return self._saved.transport()[1]

    @property
    def baud_rate(self) -> int | None:
        """Numeric connection rate, preserving zero."""
        return self._saved.transport()[2]

    def source(self) -> DropSource:
        """Return an immutable copy of the inspected values."""
        return self._saved.source()

    @classmethod
    def inspect(cls, path: Path, expected: DropFileFormat | None = None, *, allow_blank_account: bool = False) -> Self:
        """Parse without starting a session or adopting a descriptor."""
        return cls.detect(path, expected, allow_blank_account=allow_blank_account)

    @classmethod
    def detect(cls, path: Path, expected: DropFileFormat | None = None, *, allow_blank_account: bool = False) -> Self:
        """Recognize a filename or search for a unique matching file."""
        saved = _native.SavedCaller(path, "detect", [expected or DropFileFormat.NONE], allow_blank_account)
        return cls(*saved.fields(), saved)

    @classmethod
    def read(cls, path: Path, format: DropFileFormat, *, allow_blank_account: bool = False) -> Self:
        """Read a known format from a file with any name."""
        saved = _native.SavedCaller(path, "read", [format], allow_blank_account)
        return cls(*saved.fields(), saved)

    @classmethod
    def find(cls, directory: Path, order: Sequence[DropFileFormat], *, allow_blank_account: bool = False) -> Self:
        """Require a unique valid caller in the first matching format."""
        saved = _native.SavedCaller(directory, "find", order, allow_blank_account)
        return cls(*saved.fields(), saved)


@dataclass(frozen=True, slots=True)
class DropFileInfo:
    format: DropFileFormat | int
    extended: bool
    remote_access: bool


@dataclass(frozen=True, slots=True)
class LineSettings:
    port: int | None
    baud: int
    connect_speed: int
    carrier_detection: bool


@dataclass(frozen=True, slots=True)
class SerialOptions:
    address: int = 0
    irq: int = 0
    flow: FlowControl = FlowControl.DEFAULT
    receive_buffer: int = 0
    transmit_buffer: int = 0
    fifo_trigger: FifoTrigger | int = FifoTrigger.DEFAULT
    disable_fifo: bool = False
    disable_fossil: bool = False


@dataclass(frozen=True, slots=True)
class Communications:
    method: CommMethod | int
    serial: SerialOptions
    uses_socket: bool
    handle: int | None
    disable_dtr_command: str


@dataclass(frozen=True, slots=True)
class ProgramInfo:
    name: str
    version: str
    copyright: str


@dataclass(frozen=True, slots=True)
class LegacySettings:
    registration_name: str = ""
    registration_key: int = 0
    no_copyright: bool = False
    max_key_latency: timedelta = timedelta()
    swapping_disabled: bool = False
    no_ems: bool = False
    swap_path: FilePath | None = None


@dataclass(frozen=True, slots=True)
class WindowOptions:
    show: WindowShow | int = WindowShow.DEFAULT
    icon: WindowIcon | int | str | None = None


class TimeSource(IntEnum):
    """Clock limiting the session."""
    UNLIMITED = 0
    BBS = 1
    STARTUP = 2
    HOST = 3
    DOOR = 4


@dataclass(frozen=True, slots=True)
class TimeBudget:
    """Whole seconds rounded up. Check source before interpreting zero."""
    remaining: timedelta
    source: TimeSource


class ExitReason(IntEnum):
    """The shutdown cause, independent of configured exit levels."""

    EXPLICIT = 0
    CARRIER_LOST = 1
    HANGUP = 2
    TIME_EXPIRED = 3
    INACTIVITY = 4
    RETURN_TO_BBS = 5
    DOOR_LIMIT = 6
    UNKNOWN = 255


@dataclass(frozen=True, slots=True)
class ExitInfo:
    """Session values captured before the exit hook, with withheld time restored."""

    reason: ExitReason
    errorlevel: int
    hangup: bool
    minutes_remaining: int
    ansi: bool
    rip: bool


class WritebackIssue(IntEnum):
    """Outcome of the BBS update."""
    OK = 0
    STALE = 1
    IO = 2


@dataclass(frozen=True)
class WritebackInfo:
    """Accounting result with the host path and C runtime error when available."""
    code: int
    issue: WritebackIssue
    path: FilePath | None
    system_error: int | None


def writeback_info() -> WritebackInfo | None:
    """Return the completed accounting result, or None while pending."""
    result = _native.writeback_info()
    if result is None:
        return None
    code, issue, path, reason = result
    return WritebackInfo(code, WritebackIssue(issue), FilePath(path) if path else None, reason)


def writeback_error() -> int | None:
    """Native writeback error after shutdown, zero on success or skip, None until ready."""
    return _native.writeback_error()


def exit_info() -> ExitInfo | None:
    """Read the saved shutdown snapshot, including from before_exit or after close."""
    saved = _native.exit_info()
    if saved is None:
        return None
    reason, level, hangup, minutes, ansi, rip = saved
    return ExitInfo(ExitReason(reason), level, hangup, minutes, ansi, rip)


@dataclass(frozen=True, slots=True)
class LaunchSettings:
    drop_file: FilePath | None
    log_file: FilePath
    max_time: timedelta | None
    force_local: bool
    silent: bool


@dataclass(frozen=True, slots=True)
class Graphics:
    ansi: bool = False
    avatar: bool = False
    rip: bool = False


@dataclass(frozen=True, slots=True)
class ExitLevels:
    critical: int
    carrier_lost: int
    hangup: int
    time_expired: int
    inactivity: int
    return_to_bbs: int
    normal: int


@dataclass(frozen=True, slots=True)
class ExitPolicy:
    levels: ExitLevels | None = None
    terminate_on_automatic_exit: bool = False


@dataclass(frozen=True, slots=True)
class Paging:
    policy: PagePolicy = PagePolicy.HOURS
    start_minute: int = 480
    end_minute: int = 1320
    beep: timedelta = timedelta(seconds=15)
    status: StatusLine | None = None


@dataclass(frozen=True, slots=True)
class SessionPolicy:
    page: Paging = Paging()
    caller_keyboard: bool = True
    inactivity_suspended: bool = False
    clear_on_exit: bool = True
    always_clear: bool = True
    rip_window: bool = False
    full_color: bool = False
    full_updates: bool = False
    status_enabled: bool = True
    diagnostics: bool = False


@dataclass(frozen=True, slots=True)
class ColorMarkup:
    delimiter: str | None = "`"
    attribute_prefix: str | None = None


@dataclass(frozen=True, slots=True)
class ListingColors:
    title: int
    name: int
    size: int
    offline: int
    comment: int


@dataclass(frozen=True, slots=True)
class FileDisplay:
    page_pausing: bool
    allow_pause: bool
    allow_stop: bool
    remote_access_codes: bool
    simulate_modem: bool
    colors: ListingColors


@dataclass(frozen=True, slots=True)
class FieldOptions:
    row: int = 0
    column: int = 0
    normal: int = 7
    highlight: int = 14
    blank: str = "_"
    no_redraw: bool = False
    field_mode: bool = False
    strict: bool = False
    password: bool = False
    allow_cancel: bool = False
    require_full: bool = False
    auto_enter: bool = False
    auto_delete: bool = False
    keep_blank: bool = False
    fixed_literals: bool = False
    leave_blank: bool = False
    show_size: bool = False
    cp437: bool = False
    unrestricted: bool = False


@dataclass(frozen=True, slots=True)
class MultilineOptions:
    area: Rect | None = None
    format: TextFormat = TextFormat.PARAGRAPHS
    capacity: int = 3999
    grow: bool = False
    cp437: bool = False


@dataclass(frozen=True, slots=True)
class EditedField:
    action: EditAction
    bytes: bytes


@dataclass(frozen=True, slots=True)
class EditedText:
    bytes: bytes
    capacity: int


@dataclass(frozen=True, slots=True)
class OperatorKey:
    scan: int = 0
    ascii: int = 0


@dataclass(frozen=True, slots=True)
class OperatorKeys:
    chat: OperatorKey
    shell: OperatorKey
    return_to_bbs: OperatorKey
    hangup: OperatorKey
    keyboard_toggle: OperatorKey
    less_time: OperatorKey
    lockout: OperatorKey
    more_time: OperatorKey
    status: tuple[OperatorKey, ...]
    sysop_next: OperatorKey


@dataclass(frozen=True, slots=True)
class CustomLogin:
    name: str = ""
    location: str = ""
    security: int = 0
    minutes: int = 0
    graphics: Graphics = Graphics()
    baud: int = 0


@dataclass(frozen=True, slots=True)
class PageKeys:
    yes: str
    no: str
    nonstop: str


@dataclass(frozen=True, slots=True)
class Border:
    upper_left: int = 218
    top: int = 196
    upper_right: int = 191
    left: int = 179
    lower_left: int = 192
    lower_right: int = 217
    bottom: int = 0
    right: int = 0


@dataclass(frozen=True, slots=True)
class DisplayStyle:
    border: Border = Border()
    chat_operator: int = 12
    chat_caller: int = 15
    page_prompt: int = 15
    local_window: int = 25
    menu_title: int = 116
    menu_border: int = 112
    menu_text: int = 112
    menu_hotkey: int = 127
    menu_selected: int = 7
    menu_selected_hotkey: int = 15


@dataclass(frozen=True, slots=True)
class WindowStyle:
    border: int = 31
    title: int = 30
    interior: int = 23


@dataclass(frozen=True, slots=True)
class MouseButtons:
    left: bool
    middle: bool
    right: bool
    x1: bool
    x2: bool


@dataclass(frozen=True, slots=True)
class ByteEvent:
    source: InputSource
    key: int | Key


@dataclass(frozen=True, slots=True)
class BitmapEvent:
    kind: Literal["key", "close", "move", "button", "wheel"]
    key: int | Key | None = None
    position: tuple[int, int] | None = None
    buttons: MouseButtons | None = None
    wheel: tuple[int, int] | None = None


@dataclass(frozen=True, slots=True)
class PopupMenu:
    row: int
    column: int
    items: Sequence[str]
    title: str | None = None
    allow_cancel: bool = False
    pulldown: bool = False


@dataclass(frozen=True, slots=True)
class ConsolePersonality:
    name: str
    handler: Callable[[PersonalityEvent, StatusLine | OperatorKey | None, PersonalityContext], None]
    top: int = 0
    bottom: int = 22


@dataclass(frozen=True, slots=True, kw_only=True)
class LaunchOverrides:
    """Explicit application choices that take precedence over portable arguments."""
    username: str | None = None
    location: str | None = None
    bbs_name: str | None = None
    security: int | None = None
    columns: int | None = None
    rows: int | None = None
    graphics: GraphicsMode | None = None
    time_left: timedelta | None = None
    max_time: timedelta | None = None
    node: int | None = None
    local: bool = False
    silent: bool | None = None
    encoding: Encoding | None = None
    telnet_binary: TelnetBinary | None = None
    drop: Path | None = None
    socket: Socket | None = None
    serial_handle: BinaryIO | None = None

    def __post_init__(self) -> None:
        if self.graphics is not None and not isinstance(self.graphics, GraphicsMode):
            raise TypeError("graphics must be a GraphicsMode")
        if self.local + (self.socket is not None) + (self.serial_handle is not None) > 1:
            raise ValueError("conflicting connections")
        if self.socket is not None and not isinstance(self.socket, Socket):
            raise TypeError("socket must be a socket.socket")
        if self.serial_handle is not None and not callable(getattr(self.serial_handle, "fileno", None)):
            raise TypeError("serial_handle must be an open file")
        if self.node is not None:
            _number("node", self.node, 0, 65535)
        if self.columns is not None:
            _number("columns", self.columns, 1, 65535)
        if self.rows is not None:
            _number("rows", self.rows, 1, 65535)
        if self.security is not None:
            _number("security", self.security, 0, 65535)
        if self.time_left is not None:
            _units("time_left", self.time_left, timedelta(minutes=1), 32767)
        if self.max_time is not None:
            _units("max_time", self.max_time, timedelta(minutes=1), 1440)


class _Startup(TypedDict, total=False):
    overrides: LaunchOverrides
    wildcat_companions: bool
    drop_file_writeback: bool
    initial_rip_clear: bool
    local_stdio: bool
    eof_policy: EofPolicy
    disconnect_on_eof: bool
    host_managed_sighup: bool
    copyright: str
    legacy: LegacySettings
    window: WindowOptions
    native_args: Sequence[str]
    native_byte_args: Sequence[bytes]
    win_main_args: bytes
    native_help: str
    on_native_flag: Callable[[str], bool]
    on_native_option: Callable[[str, str], None]
    on_native_help: Callable[[], None]
    config_file: Path | bool
    config_keywords: Mapping[ConfigKeyword, str]
    custom_lines: Mapping[CustomLine, str]
    on_config_line: Callable[[str, str], None]
    serial: SerialOptions
    socket: Socket
    serial_handle: BinaryIO
    port: int
    baud: int
    connect_speed: int
    eight_bit: bool
    disable_dtr_command: str
    inactivity: Inactivity
    graphics: Graphics
    session_policy: SessionPolicy
    exit_policy: ExitPolicy
    features: Mapping[Feature, bool]
    input_capacity: int
    logging_enabled: bool
    deferred_log_file: Path
    color_names: Mapping[ColorWord, str]
    display_style: DisplayStyle
    prompts: Mapping[_Prompt, str]
    multiple_personalities: bool
    default_personality: Personality | str
    personalities: Sequence[ConsolePersonality]
    before_exit: Callable[[], None]
    before_chat: Callable[[], ChatDecision]
    after_chat: Callable[[], None]
    before_shell: Callable[[], None]
    after_shell: Callable[[], None]
    kernel: Callable[[], None]
    help: Callable[[], None]
    configure: Callable[[], None]
    missing_file: Callable[[], MissingFile | CustomLogin]
    local_input: Callable[[OperatorKey], None]
    time_message: Callable[[str], None]


class _LaunchError(ValueError):
    """A launcher error for which from_args prints usage."""


def add_arguments(parser: argparse.ArgumentParser) -> None:
    """Register the portable launcher flags without parsing or starting a session."""
    def decimal(value: str) -> int:
        if not value.isascii() or not value.isdecimal():
            raise argparse.ArgumentTypeError("expected decimal digits")
        return int(value)

    parser.add_argument("-l", "--local", action="store_const", dest="launch", const=True)
    parser.add_argument("-d", "--drop", dest="launch", metavar="PATH")
    parser.add_argument("--silent", action="store_true")
    parser.add_argument("-n", "--node", type=decimal)
    parser.add_argument("-t", "--time", type=decimal, metavar="MINUTES")
    parser.add_argument("--telnet-binary", type=TelnetBinary, choices=list(TelnetBinary))
    parser.add_argument("--username")
    parser.add_argument("--location")
    parser.add_argument("--bbs-name")
    parser.add_argument("--security", type=decimal)
    parser.add_argument("--columns", type=decimal)
    parser.add_argument("--rows", type=decimal)
    parser.add_argument("--time-left", type=decimal, metavar="MINUTES")
    parser.add_argument("--graphics", choices=tuple(mode.value for mode in GraphicsMode))
    parser.add_argument("--cp437-utf8", action="store_true")
    connection = parser.add_mutually_exclusive_group()
    connection.add_argument("--socket", type=decimal)
    connection.add_argument("--handle", type=decimal)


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
                 notifications: bool = False, record: DropRecord | None = None, **options: Unpack[_Startup]) -> None:
        for flag, value in (("local", local), ("silent", silent), ("notifications", notifications)):
            if not isinstance(value, bool):
                raise TypeError(f"{flag} must be a bool")
        if errors not in ("strict", "replace"):
            raise ValueError("errors must be strict or replace")
        if local and drop is not None:
            raise ValueError("choose local or drop")
        if node is not None:
            _number("node", node, 0, 65535)
        minutes = _units("max_time", max_time, timedelta(minutes=1), 1440)
        binary = None if telnet_binary is None else TelnetBinary(telnet_binary).value
        defaults = (local, silent, None if drop is None else os.fsdecode(drop), node, minutes, binary)
        args: list[str] = []
        utf8 = None if encoding is None else Encoding(encoding) == Encoding.UTF8
        unknown = options.keys() - _Startup.__annotations__.keys()
        if unknown:
            raise TypeError(f"unexpected option {min(unknown)!r}")
        if "eof_policy" in options:
            if "disconnect_on_eof" in options:
                raise ValueError("choose eof_policy or disconnect_on_eof")
            options["disconnect_on_eof"] = EofPolicy(options.pop("eof_policy")) == EofPolicy.DISCONNECT
        if "overrides" in options and not isinstance(options["overrides"], LaunchOverrides):
            raise TypeError("overrides must be LaunchOverrides")
        if "socket" in options and not isinstance(options["socket"], Socket):
            raise TypeError("socket must be a socket.socket")
        if "serial_handle" in options and not callable(getattr(options["serial_handle"], "fileno", None)):
            raise TypeError("serial_handle must be an open file")
        if ("socket" in options) + ("serial_handle" in options) + local + (drop is not None) > 1:
            raise ValueError("choose one of socket, serial_handle, local or drop")
        if log_file is not None and "deferred_log_file" in options:
            raise ValueError("choose log_file or deferred_log_file")
        if len({"native_args", "native_byte_args", "win_main_args"} & options.keys()) > 1:
            raise ValueError("choose one native argument source")
        self._launcher_args = args
        self._config = (name, version, args, errors == "replace", utf8,
                        log_file, registry, notifications, options, defaults,
                        None if record is None else record._saved)
        self._session: _native.Session | None = None
        self._busy = False
        self._scopes: list[_Scope[Any]] = []
        # The line editor returns on CR without waiting for a possible LF.
        self._after_cr: set[InputSource] = set()
        self._owner: tuple[int, int] | None = None

    @classmethod
    def from_args(cls, argv: Sequence[str] | None = None, *, name: str = "Door",
                  version: str = "", errors: _ErrorPolicy = "strict", registry: Path | None = None,
                  log_file: Path | None = None, notifications: bool = False,
                  encoding: Encoding | None = None, record: DropRecord | None = None,
                  **options: Unpack[_Startup]) -> Self:
        """Parse launcher options without invoking the native exiting parser."""
        parser = argparse.ArgumentParser(prog=name, allow_abbrev=False)
        add_arguments(parser)
        try:
            return cls.from_namespace(parser.parse_args(argv), name=name, version=version, errors=errors,
                                      registry=registry, log_file=log_file, notifications=notifications,
                                      encoding=encoding, record=record, **options)
        except _LaunchError as exc:
            parser.error(str(exc))

    @classmethod
    def from_namespace(cls, opts: argparse.Namespace, *, name: str = "Door",
                       version: str = "", errors: _ErrorPolicy = "strict", registry: Path | None = None,
                       log_file: Path | None = None, notifications: bool = False,
                       encoding: Encoding | None = None, record: DropRecord | None = None,
                       **options: Unpack[_Startup]) -> Self:
        """Use the options registered by add_arguments. Leave application flags alone."""
        if opts.launch == "":
            raise _LaunchError("drop path must not be empty")
        if opts.node is not None and not 0 <= opts.node <= 65535:
            raise _LaunchError("node must be 0 through 65535")
        if opts.time is not None and not 0 <= opts.time <= 1440:
            raise _LaunchError("time must be 0 through 1440 minutes")
        if opts.columns is not None and not 1 <= opts.columns <= 65535:
            raise _LaunchError("columns must be 1 through 65535")
        if opts.rows is not None and not 1 <= opts.rows <= 65535:
            raise _LaunchError("rows must be 1 through 65535")
        if opts.security is not None and opts.security > 65535:
            raise _LaunchError("security must be 0 through 65535")
        if opts.time_left is not None and opts.time_left > 32767:
            raise _LaunchError("time left must be 0 through 32767 minutes")
        if opts.socket is not None or opts.handle is not None:
            if opts.launch is True or "socket" in options or "serial_handle" in options:
                raise _LaunchError("conflicting connections")
            identifier = opts.socket if opts.socket is not None else opts.handle
            maximum = 2 * sys.maxsize if os.name == "nt" else (2147483647 if opts.socket is not None else 1023)
            if not 1 <= identifier <= maximum:
                raise _LaunchError("invalid communications handle")
        door = cls(name=name, version=version, errors=errors, registry=registry,
                   log_file=log_file, notifications=notifications, encoding=encoding, record=record, **options)
        if opts.launch is True:
            door._launcher_args.append("--local")
        elif isinstance(opts.launch, str):
            door._launcher_args.extend(("--drop", opts.launch))
        if opts.silent:
            door._launcher_args.append("--silent")
        if opts.cp437_utf8:
            door._launcher_args.append("--cp437-utf8")
        # Keep inherited numeric endpoints separate from Python-owned streams.
        for flag in ("node", "time", "telnet-binary", "username", "location", "bbs-name", "security", "time-left",
                     "columns", "rows", "graphics", "socket", "handle"):
            value = getattr(opts, flag.replace("-", "_"))
            if value == "":
                raise _LaunchError(f"--{flag} requires a value")
            if value is not None:
                door._launcher_args.extend(("--" + flag, str(value)))
        return door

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
        self._session = _native.Session(*self._config)
        self._owner = (os.getpid(), get_ident())
        return self

    def __exit__(self, typ: type[BaseException] | None, exc: BaseException | None,
                 tb: TracebackType | None) -> None:
        try:
            self.close()
        except BaseException as cleanup:
            if exc is None:
                raise
            raise BaseExceptionGroup("application and shutdown", [exc, cleanup]) from None

    def _finish(self, hangup: bool, code: int = 0) -> None:
        if self._busy:
            raise OwnershipError("operation already in progress")
        if self._session is not None:
            errors = self._session.close(hangup, code)
            self._session = None
            if len(errors) == 1:
                raise errors[0]
            if errors:
                raise BaseExceptionGroup("exit hook and shutdown", errors)

    def close(self) -> None:
        """Return to the BBS, keeping the caller connected."""
        self._finish(False)

    def hangup(self) -> None:
        """End the caller's connection and close this door."""
        self._finish(True)

    @property
    def writeback_info(self) -> WritebackInfo | None:
        """Read this session's final accounting result."""
        return writeback_info() if self._owner is not None and self._owner[0] == os.getpid() else None

    @property
    def writeback_error(self) -> int | None:
        """Read the writeback result even after SessionEnded."""
        return writeback_error() if self._owner is not None and self._owner[0] == os.getpid() else None

    @property
    def exit_info(self) -> ExitInfo | None:
        """The saved shutdown snapshot, or None before shutdown starts."""
        return exit_info() if self._owner is not None and self._owner[0] == os.getpid() else None

    def set_door_time_limit(self, limit: timedelta, warning: timedelta = timedelta()) -> None:
        """Start an independent allowance. Zero clears the limit or disables the warning."""
        self._active.set_door_time_limit(
            _units("limit", limit, timedelta(seconds=1), 2**32 - 1),
            _units("warning", warning, timedelta(seconds=1), 2**32 - 1),
        )

    def set_door_deadline(self, deadline: timedelta, warning: timedelta = timedelta()) -> None:
        """Set an absolute deadline on the elapsed clock. Zero expires immediately."""
        if not isinstance(deadline, timedelta):
            raise TypeError("deadline must be a timedelta")
        if deadline < timedelta():
            raise ValueError("negative deadline")
        us = deadline // timedelta(microseconds=1)
        ms = (us + 999) // 1000
        self._active.set_door_deadline(_number("deadline", ms, 0, 2**32 * 1000 - 1),
                                      _units("warning", warning, timedelta(seconds=1), 2**32 - 1))

    def clear_door_deadline(self) -> None:
        """Remove either form of runtime door limit."""
        self._active.clear_door_deadline()

    def set_door_messages(self, warning: str | None = None, expiry: str | None = None) -> None:
        """Copy literal CP437 messages. None restores the corresponding default."""
        self._active.set_door_messages(warning, expiry)

    @property
    def launch_info(self) -> LaunchInfo:
        """Read active classification and original account fields."""
        fmt, local, ident, number, keyed = self._active.launch_info()
        return LaunchInfo(DropFileFormat(fmt), local, ident, number, keyed)

    def sample_time(self) -> tuple[TimeBudget, timedelta]:
        """Return the budget and the session time used to calculate it."""
        seconds, source, at = self._active.sample_time()
        return TimeBudget(timedelta(seconds=seconds), TimeSource(source)), at

    def effective_time(self) -> TimeBudget:
        """Compare active limits without polling."""
        seconds, source = self._active.effective_time()
        return TimeBudget(timedelta(seconds=seconds), TimeSource(source))

    def set_silent(self, silent: bool) -> None:
        """Change silent mode without repeating startup or opening a new display."""
        if not isinstance(silent, bool):
            raise TypeError("silent must be a bool")
        self._active.set_silent(silent)

    def poll(self) -> None:
        """Service the cooperative kernel during computation."""
        self._active.poll()

    @property
    def user(self) -> User:
        """Copy the caller profile. Assign a modified snapshot to update it."""
        return self._active.user()

    @user.setter
    def user(self, value: User) -> None:
        if not isinstance(value, User):
            raise TypeError("user must be a User")
        self._active.set_user(value)

    @property
    def system(self) -> SystemInfo:
        """Copy BBS information. The active node cannot change."""
        return self._active.system()

    @system.setter
    def system(self, value: SystemInfo) -> None:
        if not isinstance(value, SystemInfo):
            raise TypeError("system must be a SystemInfo")
        self._active.set_system(value)

    @property
    def physical_size(self) -> tuple[int, int] | None:
        """Physical local columns and rows, or None when unavailable."""
        return self._active.physical_size()

    @property
    def screen_generation(self) -> tuple[int, int]:
        """Local and remote display generations, in that order."""
        return self._active.screen_generation()

    @property
    def geometry(self) -> Geometry:
        """Estimate current terminal dimensions separately from pagination."""
        cols, rows, page, x, y, p = self._active.geometry()
        return Geometry(cols, rows, page, SizeSource(x), SizeSource(y), SizeSource(p))

    @property
    def terminal(self) -> Terminal:
        """Copy the screen size, capabilities and wire encoding."""
        return self._active.terminal()

    @property
    def local_display_is_tty(self) -> bool:
        """Whether the local display is attached to a terminal."""
        return self._active.local_display_is_tty()

    @property
    def line_settings(self) -> LineSettings:
        """Current line rate, port and carrier detection policy."""
        return self._active.line_settings()

    @property
    def drop_file_info(self) -> DropFileInfo:
        """Active drop-file format and extended record indicators."""
        return self._active.drop_file_info()

    @property
    def communications(self) -> Communications:
        """Effective transport, serial settings and diagnostic handle."""
        return self._active.communications()

    @property
    def program_info(self) -> ProgramInfo:
        """Program name, version and copyright."""
        return self._active.program_info()

    @property
    def legacy(self) -> LegacySettings:
        """Read or replace registration and swapping settings."""
        return self._active.legacy()

    @legacy.setter
    def legacy(self, value: LegacySettings) -> None:
        if not isinstance(value, LegacySettings):
            raise TypeError("legacy must be a LegacySettings")
        self._active.set_legacy(value)

    @property
    def window_options(self) -> WindowOptions:
        """Windows frame startup settings."""
        return self._active.window_options()

    @property
    def launch_settings(self) -> LaunchSettings:
        """Effective paths, time cap and local launch flags."""
        return self._active.launch_settings()

    @property
    def config_file(self) -> FilePath | None:
        """Selected configuration path, if enabled."""
        return self._active.config_file()

    @property
    def input_capacity(self) -> int:
        """Native input queue capacity."""
        return self._active.input_capacity()

    @property
    def session_policy(self) -> SessionPolicy:
        """Read or replace the session and paging policies."""
        return self._active.session_policy()

    @session_policy.setter
    def session_policy(self, value: SessionPolicy) -> None:
        if not isinstance(value, SessionPolicy):
            raise TypeError("session_policy must be a SessionPolicy")
        self._active.set_session_policy(value)

    @property
    def exit_policy(self) -> ExitPolicy:
        """Exit codes and automatic termination policy."""
        return self._active.exit_policy()

    @exit_policy.setter
    def exit_policy(self, value: ExitPolicy) -> None:
        if not isinstance(value, ExitPolicy):
            raise TypeError("exit_policy must be a ExitPolicy")
        self._active.set_exit_policy(value)

    @property
    def withheld_time(self) -> timedelta:
        """Time kept back by the maximum session limit."""
        return self._active.withheld_time()

    @property
    def last_diagnostic(self) -> int | None:
        """Most recent native diagnostic without clearing it."""
        return self._active.last_diagnostic()

    @property
    def display_style(self) -> DisplayStyle:
        """Frame glyphs and built-in attributes for future drawing."""
        return self._active.display_style()

    @display_style.setter
    def display_style(self, value: DisplayStyle) -> None:
        if not isinstance(value, DisplayStyle):
            raise TypeError("display_style must be a DisplayStyle")
        self._active.set_display_style(value)

    @property
    def attribute(self) -> int | None:
        """Current screen attribute when available."""
        return self._active.attribute()

    @property
    def color_markup(self) -> ColorMarkup:
        """Delimiters for explicitly marked-up output."""
        return self._active.color_markup()

    @color_markup.setter
    def color_markup(self, value: ColorMarkup) -> None:
        if not isinstance(value, ColorMarkup):
            raise TypeError("color_markup must be a ColorMarkup")
        self._active.set_color_markup(value)

    @property
    def file_display(self) -> FileDisplay:
        """File paging, controls, modem simulation and listing colors."""
        return self._active.file_display()

    @file_display.setter
    def file_display(self, value: FileDisplay) -> None:
        if not isinstance(value, FileDisplay):
            raise TypeError("file_display must be a FileDisplay")
        self._active.set_file_display(value)

    @property
    def screen_snapshot_size(self) -> int:
        """Bytes required for a complete native screen snapshot."""
        return self._active.screen_snapshot_size()

    @property
    def elapsed(self) -> timedelta:
        """Elapsed session time with millisecond resolution."""
        return self._active.elapsed()

    @property
    def operator_keys(self) -> OperatorKeys:
        """Built-in local command mappings."""
        return self._active.operator_keys()

    @operator_keys.setter
    def operator_keys(self, value: OperatorKeys) -> None:
        if not isinstance(value, OperatorKeys):
            raise TypeError("operator_keys must be a OperatorKeys")
        self._active.set_operator_keys(value)

    @property
    def last_hotkey(self) -> OperatorKey | None:
        """Last custom operator key if still recorded."""
        return self._active.last_hotkey()

    @property
    def status_line(self) -> StatusLine:
        """Selected Windows console status display."""
        return self._active.status_line()

    @status_line.setter
    def status_line(self, value: StatusLine) -> None:
        if not isinstance(value, StatusLine):
            raise TypeError("status_line must be a StatusLine")
        self._active.set_status_line(value)

    @property
    def status_redraw_pending(self) -> bool:
        """Whether the console needs a full redraw."""
        return self._active.status_redraw_pending()

    @property
    def page_keys(self) -> PageKeys:
        """Case-insensitive responses to the listing prompt."""
        return self._active.page_keys()

    @page_keys.setter
    def page_keys(self, value: PageKeys) -> None:
        if not isinstance(value, PageKeys):
            raise TypeError("page_keys must be a PageKeys")
        self._active.set_page_keys(value)

    @property
    def chat_active(self) -> bool:
        """Whether native operator chat is running."""
        return self._active.chat_active()

    @property
    def logging_enabled(self) -> bool:
        """Policy for future log entries."""
        return self._active.logging_enabled()

    @logging_enabled.setter
    def logging_enabled(self, value: bool) -> None:
        if not isinstance(value, bool):
            raise TypeError("logging_enabled must be a bool")
        self._active.set_logging_enabled(value)

    @property
    def spawn_freeze_time(self) -> bool:
        """Whether a waited child freezes the caller clock."""
        return self._active.spawn_freeze_time()

    @spawn_freeze_time.setter
    def spawn_freeze_time(self, value: bool) -> None:
        if not isinstance(value, bool):
            raise TypeError("spawn_freeze_time must be a bool")
        self._active.set_spawn_freeze_time(value)

    @property
    def ansi(self) -> bool:
        """Read or change the live ANSI setting."""
        return self.terminal.ansi

    @ansi.setter
    def ansi(self, value: bool) -> None:
        self._active.set_ansi(value)

    @property
    def avatar(self) -> bool:
        """Read or change the live AVATAR setting."""
        return self.terminal.avatar

    @avatar.setter
    def avatar(self, value: bool) -> None:
        self._active.set_avatar(value)

    @property
    def rip(self) -> bool:
        """Read or change the live RIP setting."""
        return self.terminal.rip

    @rip.setter
    def rip(self, value: bool) -> None:
        self._active.set_rip(value)

    @property
    def eight_bit(self) -> bool:
        """Read or change the live eight bit setting."""
        return self.terminal.eight_bit

    @eight_bit.setter
    def eight_bit(self, value: bool) -> None:
        self._active.set_eight_bit(value)

    @property
    def encoding(self) -> Encoding:
        """Read or change the live encoding setting."""
        return self.terminal.encoding

    @encoding.setter
    def encoding(self, value: Encoding) -> None:
        self._active.set_encoding(value)

    @property
    def carrier_detection(self) -> bool:
        """Read or change the live carrier detection setting."""
        return self.line_settings.carrier_detection

    @carrier_detection.setter
    def carrier_detection(self, value: bool) -> None:
        self._active.set_carrier_detection(value)

    def force_status_update(self) -> None:
        """Refresh the Windows operator status immediately."""
        self._active.force_status_update()

    def request_status_redraw(self) -> None:
        """Schedule a full console redraw."""
        self._active.request_status_redraw()

    def open_log(self) -> None:
        """Open the configured log or DOOR.LOG."""
        self._active.open_log()

    def chat(self) -> None:
        """Start native operator chat."""
        self._active.chat()
        self._after_cr.clear()

    def take_diagnostic(self) -> int | None:
        """Return and clear the last diagnostic."""
        return self._active.take_diagnostic()

    def autodetect(self) -> Terminal:
        """Probe for terminal capabilities and return a fresh snapshot."""
        return self._active.autodetect()

    def config_keyword(self, keyword: ConfigKeyword) -> str:
        """Get the active configuration spelling."""
        return self._active.config_keyword(keyword)

    def custom_line(self, line: CustomLine) -> str:
        """Get the active custom drop-file field spelling."""
        return self._active.custom_line(line)

    def color_name(self, word: ColorWord) -> str:
        """Get the localized color word."""
        return self._active.color_name(word)

    def feature_enabled(self, feature: Feature) -> bool:
        """Check a native feature switch."""
        return self._active.feature_enabled(feature)

    def unbind_key(self, key: OperatorKey) -> bool:
        """Remove an application hotkey, returning whether it existed."""
        return self._active.unbind_key(key)

    def prompt(self, prompt: _Prompt) -> str | None:
        """Read a message template, or None for a suppressed message."""
        return self._active.prompt(prompt)

    def suppress_prompt(self, prompt: _Prompt) -> None:
        """Suppress an optional chat, shell or hangup message."""
        self._active.suppress_prompt(prompt)

    def set_personality(self, personality: Personality | str) -> None:
        """Select a built-in or registered Windows console personality."""
        self._active.set_personality(personality)

    def set_dtr(self, high: bool) -> None:
        """Raise or lower the serial DTR line."""
        self._active.set_dtr(high)

    def set_disable_dtr_command(self, command: str) -> None:
        """Replace the modem hangup command."""
        self._active.set_disable_dtr_command(command)

    def parse_color(self, description: str) -> int:
        """Parse a localized attribute description."""
        return self._active.parse_color(description)

    def print_colored(self, text: str) -> None:
        """Display trusted text with color markup."""
        self._active.print_colored(text)

    def write_colored(self, data: bytes) -> None:
        """Display marked-up CP437 bytes."""
        self._active.write_colored(data)

    def list_files(self, path: Path) -> None:
        """Display a FILES.BBS listing or a directory listing."""
        self._active.list_files(path)

    def run_command(self, command: str) -> None:
        """Run trusted native command text and wait."""
        self._active.run_command(command)

    def set_unsolicited_output(self, enabled: bool) -> bool:
        """Set kernel output policy and return the previous value."""
        return self._active.set_unsolicited_output(enabled)

    def set_feature_enabled(self, feature: Feature, enabled: bool) -> None:
        """Change an adjustable native feature switch."""
        self._active.set_feature_enabled(feature, enabled)

    def set_prompt(self, prompt: _Prompt, text: str) -> None:
        """Replace a literal or formatted native message."""
        self._active.set_prompt(prompt, text)

    def send_file_section(self, path: Path, section: str) -> None:
        """Display one named section of a screen file."""
        self._active.send_file_section(path, section)

    def shutdown(self, code: int = 0, *, hangup: bool = False) -> None:
        """Close with a native exit code and optional disconnect."""
        if not isinstance(hangup, bool):
            raise TypeError("hangup must be a bool")
        self._finish(hangup, _number("code", code, -2147483648, 2147483647))

    def exit_process(self, code: int = 0, *, hangup: bool = False) -> Never:
        """Shut down, then signal normal Python process exit."""
        self.shutdown(code, hangup=hangup)
        raise SystemExit(code)

    def check_callbacks(self) -> None:
        """Raise the first pending exception from a synchronous native hook."""
        self._active.check_callbacks()

    @property
    def chat_control(self) -> ChatControl:
        """A stop handle safe to use in an owner-thread callback."""
        return self._active.chat_control()

    @property
    def hotkeys(self) -> list[OperatorKey]:
        """Additional keys registered by the application or personality."""
        return self._active.hotkeys()

    def bind_key(self, key: OperatorKey, handler: Callable[[], None]) -> None:
        """Call handler synchronously on a local operator key."""
        if not callable(handler):
            raise TypeError("handler must be callable")
        self._active.bind_key(key, handler)

    def split_command_line(self, command: bytes) -> list[bytes]:
        """Split native command bytes, retaining the program-name position."""
        return self._active.split_command_line(command)

    def run_program(self, path: Path, args: Sequence[str] = (), *,
                    env: Mapping[str, str] | None = None, arg0: str | None = None) -> int:
        """Run a program with literal arguments and return the native exit status."""
        return self._active.program(path, args, None if env is None else list(env.items()), arg0, True)

    def launch_program(self, path: Path, args: Sequence[str] = (), *,
                       env: Mapping[str, str] | None = None, arg0: str | None = None) -> None:
        """Launch without waiting. The child may outlive this session."""
        self._active.program(path, args, None if env is None else list(env.items()), arg0, False)

    def poll_input(self) -> TimedInput | None:
        """Translate queued bytes without waiting for a continuation."""
        with self._operation() as session:
            while (data := session.poll_input()) is not None:
                (remote, kind, char, number), arrival = data
                source = InputSource.REMOTE if remote else InputSource.LOCAL
                if source in self._after_cr:
                    self._after_cr.remove(source)
                    if char == "\n":
                        continue
                return TimedInput(InputEvent(source, Key(KeyKind(kind), char, number)), arrival)
        return None

    def read_event_until(self, deadline: timedelta) -> InputEvent | None:
        """Read through an absolute session deadline. Expired deadlines consume nothing."""
        if not isinstance(deadline, timedelta):
            raise TypeError("deadline must be a timedelta")
        with self._operation() as session:
            while (event := session.event(0, deadline)) is not None:
                remote, kind, char, number = event
                source = InputSource.REMOTE if remote else InputSource.LOCAL
                if source in self._after_cr:
                    self._after_cr.remove(source)
                    if char == "\n":
                        continue
                return InputEvent(source, Key(KeyKind(kind), char, number))
        return None

    def read_byte(self, timeout: timedelta | None = None) -> int | None:
        """Read one remote data byte, returning None on timeout."""
        try:
            return self.read_raw(1, timeout)[0]
        except TimeoutError:
            return None

    def read_byte_event(self, mode: InputMode = InputMode.NORMAL,
                        timeout: timedelta | None = None, *,
                        until: timedelta | None = None) -> ByteEvent | None:
        """Read a wire or CP437 byte or an extended key with source information."""
        _wait(timeout, until)
        event = self._active.byte_event(mode, timeout, until)
        if event is not None:
            self._after_cr.discard(event.source)
        return event

    @property
    def last_key_source(self) -> InputSource:
        """Source of the most recent legacy byte queue read."""
        return self._active.last_key_source()

    def read_key_byte(self) -> int:
        """Wait for a legacy keyboard byte, skipping LF."""
        result = self._active.key_byte(True)
        assert result is not None
        self._after_cr.discard(self.last_key_source)
        return result

    def poll_key_byte(self) -> int | None:
        """Return an available non-LF byte. NUL and an empty queue both give None."""
        result = self._active.key_byte(False)
        if result is not None:
            self._after_cr.discard(self.last_key_source)
        return result

    def answer_byte(self, choices: bytes) -> int:
        """Match single-byte choices without echo, retaining their supplied case."""
        result = self._active.answer_byte(choices)
        self._after_cr.discard(self.last_key_source)
        return result

    def read_line_bytes(self, capacity: int, minimum: int = 0, maximum: int = 255) -> bytes:
        """Echo bytes in the inclusive range. Enter completes and Backspace erases."""
        result = self._active.line_bytes(_number("capacity", capacity, 1, 2147483647),
                                         _number("minimum", minimum, 0, 255),
                                         _number("maximum", maximum, 0, 255))
        self._after_cr.clear()
        return result

    def edit_field(self, format: str, initial: bytes | None = None,
                   options: FieldOptions = FieldOptions()) -> EditedField:
        """Edit a formatted byte field and return the text and navigation action."""
        result = self._active.edit_field(format, initial, options)
        self._after_cr.clear()
        return result

    def edit_multiline(self, initial: bytes = b"", options: MultilineOptions = MultilineOptions(),
                       menu: Callable[[bytes], MenuAction] | None = None) -> EditedText:
        """Edit a byte document, optionally calling menu on Escape or Ctrl-Z."""
        result = self._active.edit_multiline(initial, options, menu)
        self._after_cr.clear()
        return result

    def hotkey_menu(self, path: Path, choices: bytes, *, wait: bool = True) -> int | MenuResult:
        """Accept a single-byte choice during display or optionally wait afterwards."""
        result = self._active.hotkey_menu(path, choices, wait)
        if isinstance(result, int):
            self._after_cr.clear()
        return result

    def repeat(self, character: str, count: int) -> None:
        """Display a character up to 255 times."""
        self._active.repeat(character, _number("count", count, 0, 255))

    def read_cells(self, rect: Rect) -> list[Cell]:
        """Copy an inclusive rectangle in row-major order."""
        return self._active.read_cells(_checked_rect(rect))

    def write_cells(self, rect: Rect, cells: Sequence[Cell]) -> None:
        """Replace an inclusive rectangle with row-major character/attribute pairs."""
        self._active.write_cells(_checked_rect(rect), cells)

    def save_local_screen(self) -> LocalScreen:
        """Capture the legacy local window, up to 80 by 25."""
        return self._active.save_local_screen()

    def restore_local_screen(self, screen: LocalScreen) -> None:
        """Restore a legacy local snapshot."""
        self._active.restore_local_screen(screen)

    def window(self, rect: Rect, title: str = "",
               style: WindowStyle = WindowStyle()) -> AbstractContextManager[None]:
        """Draw a temporary framed window and restore its contents on exit."""
        return _Scope(self, lambda s: s.window(_checked_rect(rect), title, style), None)

    def popup_menu(self, menu: PopupMenu) -> int | PopupResult:
        """Display a one-shot menu and return a zero-based index or navigation result."""
        result = self._active.choose(menu, False)
        self._after_cr.clear()
        return result

    def popup(self, menu: PopupMenu) -> AbstractContextManager[Popup]:
        """Retain the menu between selections inside a with block."""
        popup = Popup(self, menu)
        return _Scope(self, lambda s: s.popup(), popup)

    def bitmap(self, width: int, height: int, colors: int, *,
               aspect_ratio: tuple[int, int] | None = None) -> AbstractContextManager[Bitmap]:
        """Open indexed operator graphics until context exit."""
        return _Scope(self, lambda s: s.bitmap(width, height, colors, aspect_ratio), Bitmap(self))

    def _check_reservation(self) -> None:
        if any(isinstance(scope._value, Reservation) for scope in self._scopes):
            raise OwnershipError("a reservation is already outstanding")

    def request_reservation(self, name: str) -> AbstractContextManager[Reservation]:
        """Queue a ticket on entry. Wait for acquisition before opening shared files."""
        def enter(session: _native.Session) -> None:
            self._check_reservation()
            session.request(name)
        return _Scope(self, enter, Reservation(self))

    @contextmanager
    def reservation(self, name: str, timeout: timedelta | None = None) -> Iterator[None]:
        """Acquire a named ticket before entering the protected block."""
        with self.request_reservation(name) as ticket:
            if not ticket.wait(timeout):
                raise TimeoutError("reservation timed out")
            yield

    def finish_page(self, page: Pager) -> None:
        """Flush a trailing carriage return once without prompting."""
        with self._operation() as session:
            session.finish_page(page.after_cr)
            page.after_cr = False

    def page_chunk(self, page: Pager, data: bytes) -> int:
        """Display CP437 up to a boundary. Zero on nonempty input means pause."""
        state = (_number("rows", page.rows, 0, 65535),
                 _number("lines", page.lines, 0, 65535), page.after_cr)
        with self._operation() as session:
            n, page.lines, page.after_cr = session.page_chunk(state, data)
            return n

    @property
    def supports_color(self) -> bool:
        """Whether the caller supports color changes."""
        return self._active.supports_color()

    @property
    def supports_cursor(self) -> bool:
        """Whether the caller supports cursor positioning."""
        return self._active.supports_cursor()

    def canvas_capabilities(self, frame: Canvas, target: Destination,
                            mode: CanvasMode = CanvasMode()) -> CanvasCapabilities:
        """Query a session destination before painting."""
        return CanvasCapabilities(*self._active.canvas_capabilities(frame._grid, target.value, mode))

    def present(self, frame: Canvas, target: Destination, mode: CanvasMode = CanvasMode(), *,
                origin: tuple[int, int] = (0, 0)) -> None:
        """Draw changed cells on one session destination."""
        self._active.present_canvas(frame._grid, target.value, mode, origin)

    def print_batch(self, runs: Sequence[tuple[str, int]]) -> None:
        """Display literal (text, PC attribute) pairs and restore color once."""
        batch = [(text, int(attr) if isinstance(attr, Color)
                  else _number("attribute", attr, 0, 255)) for text, attr in runs]
        self._active.print_batch(batch)

    def print(self, text: str, *, fg: Color | None = None, bg: Color = Color.BLACK) -> None:
        """Display literal text on both screens."""
        attribute = _literal_attribute(fg, bg)
        if attribute is None:
            self._active.display(text)
        else:
            self._active.literal(text, attribute)

    def println(self, text: str = "", *, fg: Color | None = None, bg: Color = Color.BLACK) -> None:
        """Display literal text followed by CR LF."""
        self.print(text + "\r\n", fg=fg, bg=bg)

    @staticmethod
    def notify_hangup() -> None:
        """Report a Unix stdio disconnect from any Python thread."""
        _native.Session.notify_hangup()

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

    def try_set_cursor(self, row: int, column: int) -> bool:
        """Move the cursor or return False if the position no longer fits."""
        return self._active.try_set_cursor(_number("row", row, 0, 65535),
                                           _number("column", column, 0, 65535))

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

    def scroll(self, rect: Rect, distance: int, *, overwrite: bool = False) -> None:
        """Scroll an inclusive rectangle up by positive rows or down by negative rows."""
        self._active.scroll(_checked_rect(rect), _number("distance", distance, -2147483648, 2147483647), overwrite)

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
        """Check for a queued byte or replayed event without consuming it."""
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
                event = session.event(ms, None)
                while event is not None:
                    remote, kind, char, number = event
                    source = InputSource.REMOTE if remote else InputSource.LOCAL
                    if source in self._after_cr:
                        self._after_cr.remove(source)
                        if char == "\n":
                            # Timed reads resume with the remaining budget.
                            # A zero poll can still find another queued key.
                            event = session.event(0, None) if ms == 0 else None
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

    def _read_prompt(self, capacity: int, utf8: bool, keys: str | None, default: str | None,
                     echo: bool, newline: bool, edit: bool, mask: bytes | None,
                     cancel: int | str, deadline: timedelta | None, *, discard: bool = False,
                     controls: bool = False, cp437_only: bool = False) -> bytes | None:
        _number("capacity", capacity, 1, 65534)
        if mask is not None and (not isinstance(mask, bytes) or len(mask) != 1
                                 or mask[0] < 32 or mask[0] == 127):
            raise ValueError("expected one printable CP437 mask byte")
        if deadline is not None and not isinstance(deadline, timedelta):
            raise TypeError("deadline must be a timedelta")
        if deadline is not None and deadline < timedelta():
            raise ValueError("negative deadline")
        display = (echo, newline, not edit, mask[0] if mask else 0,
                   _cancel_scalar(cancel),
                   InputSource.LOCAL in self._after_cr, InputSource.REMOTE in self._after_cr,
                   discard, controls, cp437_only)
        with self._operation() as session:
            try:
                return session.read_prompt(capacity, utf8, display, keys, default, deadline)
            finally:
                self._after_cr.clear()

    def _prompt_sources(self, deadline: timedelta | None) -> tuple[bool, bool]:
        if deadline is not None and not isinstance(deadline, timedelta):
            raise TypeError("deadline must be a timedelta")
        if deadline is not None and deadline < timedelta():
            raise ValueError("negative deadline")
        return InputSource.LOCAL in self._after_cr, InputSource.REMOTE in self._after_cr

    def pause(self, message: str = "", *, enter_only: bool = False,
              deadline: timedelta | None = None, newline: bool = True,
              fg: Color | None = None, bg: Color = Color.BLACK) -> str:
        """Wait for a key or Enter. Extended keys return a NUL character."""
        attribute = _literal_attribute(fg, bg)
        after = self._prompt_sources(deadline)
        with self._operation() as session:
            try:
                return session.pause(message, enter_only, after, deadline, (newline, attribute))
            finally:
                self._after_cr.clear()

    def select_page(self, items: Sequence[str], page: ChoicePage, *,
                    deadline: timedelta | None = None) -> Selection | None:
        """Return (index, selected), or None on Q or Escape.

        When selected is false, fetch a new page starting at index.
        """
        if isinstance(items, str):
            raise TypeError("expected a sequence of labels")
        _number("count", len(items), 1, 9)
        after = self._prompt_sources(deadline)
        with self._operation() as session:
            try:
                result = session.select_page(items, (page.total, page.size, page.first),
                                           (page.previous, page.next, page.quit),
                                           (page.label_attribute, page.prompt_attribute),
                                           after, deadline)
                return None if result is None else Selection(*result)
            finally:
                self._after_cr.clear()

    def select(self, items: Sequence[str], *, page_size: int = 9,
               deadline: timedelta | None = None) -> int | None:
        """Choose a zero-based index from numbered pages. Q or Escape cancels."""
        if isinstance(items, str):
            raise TypeError("expected a sequence of labels")
        _number("count", len(items), 1, 65535)
        _number("page_size", page_size, 1, 9)
        after = self._prompt_sources(deadline)
        with self._operation() as session:
            try:
                return session.select(items, page_size, after, deadline)
            finally:
                self._after_cr.clear()

    def read_int(self, minimum: int, maximum: int, *, default: int | None = None,
                 invalid: str | None = None, invalid_fg: Color | None = None,
                 invalid_bg: Color = Color.BLACK, echo: bool = False, newline: bool = False,
                 edit: bool = True, cancel: int | str = 0, deadline: timedelta | None = None) -> int | None:
        """Read a bounded integer. Pass invalid text to retry after a bad response."""
        _number("minimum", minimum, -(2**31), 2**31 - 1)
        _number("maximum", maximum, minimum, 2**31 - 1)
        if default is not None:
            _number("default", default, minimum, maximum)
        if deadline is not None and not isinstance(deadline, timedelta):
            raise TypeError("deadline must be a timedelta")
        if deadline is not None and deadline < timedelta():
            raise ValueError("negative deadline")
        display = (echo, newline, not edit, 0, _cancel_scalar(cancel),
                   InputSource.LOCAL in self._after_cr, InputSource.REMOTE in self._after_cr)
        with self._operation() as session:
            try:
                return session.read_int((minimum, maximum), display, default, invalid, deadline,
                                        _literal_attribute(invalid_fg, invalid_bg))
            finally:
                self._after_cr.clear()

    def read_line_with(self, capacity: int, *, echo: bool = False, newline: bool = False,
                       edit: bool = True, mask: bytes | None = None, cancel: int | str = 0,
                       deadline: timedelta | None = None, discard: bool = False) -> str | None:
        """Read up to capacity UTF-8 bytes. Cancellation returns None."""
        data = self._read_prompt(capacity, True, None, None, echo, newline, edit, mask, cancel, deadline,
                                 discard=discard)
        return None if data is None else data.decode()

    def read_cp437(self, capacity: int, *, echo: bool = False, newline: bool = False,
                   edit: bool = True, mask: bytes | None = None, cancel: int | str = 0,
                   deadline: timedelta | None = None, discard: bool = False) -> bytes | None:
        """Read CP437 bytes. Set discard to skip excess or unmappable characters."""
        return self._read_prompt(capacity, False, None, None, echo, newline, edit, mask, cancel, deadline,
                                 discard=discard)

    def read_char(self, *, echo: bool = False, newline: bool = False, mask: bytes | None = None,
                  cancel: int | str = 0, deadline: timedelta | None = None, controls: bool = False,
                  cp437_only: bool = False) -> str | None:
        """Skip extended keys, including remote DEL. Set controls to accept nonzero control characters."""
        data = self._read_prompt(4, True, "", None, echo, newline, False, mask, cancel, deadline,
                                 controls=controls, cp437_only=cp437_only)
        return None if data is None else data.decode()

    def answer(self, choices: str, *, default: str | None = None, echo: bool = False,
               newline: bool = False, deadline: timedelta | None = None) -> str:
        """Match printable ASCII, optionally selecting a default on Enter."""
        if not choices or not choices.isascii() or not choices.isprintable():
            raise ValueError("expected printable ASCII choices")
        if default is not None and (len(default) != 1 or not default.isascii()
                                    or default.lower() not in choices.lower()):
            raise ValueError("default must be a listed choice")
        if default is not None or echo or newline or deadline is not None:
            data = self._read_prompt(1, False, choices, default, echo, newline, False, None, 0, deadline)
            assert data is not None
            return data.decode("ascii")
        while True:
            key = self.read_key()
            if key.char and key.char.isascii():
                index = choices.lower().find(key.char.lower())
                if index >= 0:
                    return choices[index]

    def read_line(self, max_bytes: int) -> str:
        """Echo and edit up to max_bytes on the wire. CR, LF and CRLF end a line."""
        line = _Line(self, max_bytes)
        while True:
            result = line.accept(self, self.read_event())
            if result is not None:
                return result

    def log(self, message: str) -> None:
        """Append a line to the configured log file and flush it."""
        self._active.log(message)

    def menu(self, path: Path, choices: str) -> str | None:
        """Display a menu and read a choice. Return None if the file cannot open."""
        choice = self._active.menu(path, choices)
        if choice is not None:
            self._after_cr.clear()
        return choice

    def can_page(self) -> bool:
        """Check the current operator paging schedule without prompting."""
        return self._active.can_page()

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
        self._check_reservation()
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


def _wait(timeout: timedelta | None, until: timedelta | None) -> None:
    if timeout is not None:
        _milliseconds(timeout)
        if until is not None:
            raise ValueError("choose timeout or until")


class _Scope(AbstractContextManager[_T]):
    """A single stack entry. Validate ownership before consuming a handle."""

    def __init__(self, door: Door, enter: Callable[[_native.Session], None], value: _T):
        self._door = door
        self._enter = enter
        self._value = value
        self._entered = False
        self._abandoned = False

    def __enter__(self) -> _T:
        if self._entered:
            raise OwnershipError("scope already entered")
        with self._door._operation() as session:
            self._enter(session)
            self._door._scopes.append(self)
            self._entered = True
            return self._value

    def __exit__(self, typ: type[BaseException] | None, exc: BaseException | None,
                 tb: TracebackType | None) -> None:
        errors: list[BaseException] = []
        try:
            with self._door._operation() as session:
                scopes = self._door._scopes
                if self not in scopes or self._abandoned:
                    raise OwnershipError("scope is not active")
                self._abandoned = True
                if scopes[-1] is not self:
                    raise OwnershipError("scopes exited out of order")
                while scopes and scopes[-1]._abandoned:
                    scopes.pop()
                    try:
                        session.pop()
                    except BaseException as error:
                        errors.append(error)
        except BaseException as error:
            errors.append(error)
        if errors:
            if exc is not None:
                errors.insert(0, exc)
            if len(errors) == 1:
                raise errors[0]
            raise BaseExceptionGroup("scope cleanup", errors) from None


class _Suppression(_Scope[None], ContextDecorator):
    def __init__(self, door: Door):
        super().__init__(door, lambda s: s.suppress(), None)

    def _recreate_cm(self) -> _Suppression:
        return _Suppression(self._door)


class _Resource:
    def __init__(self, door: Door):
        self._door = door

    @property
    def _active(self) -> _native.Session:
        session = self._door._active
        scopes = self._door._scopes
        if not scopes or scopes[-1]._value is not self:
            raise OwnershipError("resource is closed or hidden by an inner scope")
        return session


class LocalTerminal:
    """Own a local console before starting a caller session."""

    def __init__(self) -> None:
        self._editor = _native.LocalTerminal()

    def __enter__(self) -> Self:
        return self

    def __exit__(self, *exc: object) -> None:
        self.close()

    def close(self) -> None:
        """Restore the original console and report any failure."""
        self._editor.close()

    def size(self) -> tuple[int, int]:
        """Measure the current viewport in columns and rows."""
        return self._editor.size()

    def canvas_capabilities(self, frame: Canvas, mode: CanvasMode = CanvasMode()) -> CanvasCapabilities:
        """Query the editor console before painting."""
        return CanvasCapabilities(*self._editor.canvas_capabilities(frame._grid, mode))

    def present(self, frame: Canvas, mode: CanvasMode = CanvasMode(), *,
                origin: tuple[int, int] = (0, 0)) -> None:
        """Paint the editor viewport independently of any caller session."""
        self._editor.present(frame._grid, mode, origin)

    def poll(self) -> Key | None:
        """Return a complete key or None without blocking."""
        value = self._editor.poll()
        if value is None:
            return None
        kind, char, number = value
        return Key(KeyKind(kind), char, number)


class FileLock:
    """Own a separate lock file before, during or after a door session."""

    def __init__(self, path: Path, *, shared: bool = False, native: bool = False,
                 timeout: timedelta | None = None) -> None:
        if timeout is not None:
            _milliseconds(timeout)
        self._lock: _native.FileLock | None = _native.FileLock(path, shared, timeout, native)

    @classmethod
    def try_acquire(cls, path: Path, *, shared: bool = False, native: bool = False) -> Self | None:
        """Poll once. Return None only when a conflicting lock is held."""
        ticket = _native.FileLock.try_acquire(path, shared, native)
        if ticket is None:
            return None
        result = cls.__new__(cls)
        result._lock = ticket
        return result

    def __enter__(self) -> Self:
        if self._lock is None:
            raise ValueError("closed file lock")
        return self

    def close(self) -> None:
        """Release this acquisition once."""
        if self._lock is not None:
            self._lock.close()
            self._lock = None

    def __exit__(self, *exc: object) -> None:
        self.close()


class Reservation(_Resource):
    """Pending or acquired reservation. Context exit cancels or releases it."""

    def poll(self) -> bool:
        """Check once for acquisition without waiting."""
        return self.wait(timedelta())

    def wait(self, timeout: timedelta | None = None) -> bool:
        """Wait for acquisition, preserving queue position on timeout."""
        _wait(timeout, None)
        return self._active.acquired(timeout, None)

    def wait_until(self, deadline: timedelta) -> bool:
        """Check for acquisition by an absolute session deadline."""
        if not isinstance(deadline, timedelta):
            raise TypeError("deadline must be a timedelta")
        return self._active.acquired(None, deadline)


class Popup(_Resource):
    """An active menu level in a Door.popup block."""

    def __init__(self, door: Door, menu: PopupMenu):
        super().__init__(door)
        self._menu = menu

    def choose(self) -> int | PopupResult:
        """Display or resume the menu, retaining a selection until exit."""
        result = self._active.choose(self._menu, True)
        self._door._after_cr.clear()
        return result


class Bitmap(_Resource):
    """Local indexed graphics within a Door.bitmap block."""

    def present(self, pixels: bytes, stride: int, palette: Sequence[tuple[int, int, int]]) -> None:
        """Present one complete image using a palette of RGB triples."""
        self._active.present(pixels, stride, palette)

    def set_pointer_visible(self, visible: bool) -> None:
        """Show or hide the host pointer without disabling input."""
        self._active.pointer(visible)

    def wait(self, timeout: timedelta | None = None, *,
             until: timedelta | None = None) -> BitmapEvent | None:
        """Read local graphics input, returning None on timeout."""
        _wait(timeout, until)
        return self._active.bitmap_event(timeout, until)


class _Line:
    """Shared editing state for synchronous and asynchronous line input."""

    def __init__(self, door: Door, max_bytes: int):
        self.limit = _number("max_bytes", max_bytes, 1, 65534)
        self.encoding = door.terminal.encoding
        self.text: list[str] = []
        self.size = 0

    def accept(self, door: Door, event: InputEvent) -> str | None:
        char = event.key.char
        if char in ("\r", "\n"):
            if char == "\r":
                door._after_cr.add(event.source)
            door.println()
            return "".join(self.text)
        if char in ("\b", "\x7f") or event.key.kind is KeyKind.DELETE:
            if self.text:
                self.size -= len(self.text.pop().encode(self.encoding))
                door.print("\b \b")
        elif char and char.isprintable():
            width = len(char.encode(self.encoding))
            if self.size + width <= self.limit:
                door.print(char)
                self.text.append(char)
                self.size += width
        return None


from ._async import AsyncDoor as AsyncDoor
