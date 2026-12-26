"""Script a disposable BBSDEV, DOORDROP, DOOR32, GAP or Wildcat caller against a door executable in any language."""

from collections import deque
from collections.abc import Iterable, Mapping, Sequence
from dataclasses import dataclass
import math
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile
import time
from threading import Event

__all__ = ["Reply", "run_door", "DoorRun", "CallerError", "CallerTimeout"]


@dataclass(frozen=True, slots=True)
class DoorRun:
    """Process status, bytes received by the caller and separate diagnostics."""

    returncode: int
    transcript: bytes
    stdout: bytes
    stderr: bytes
    encoding: str = "IBM437"
    telnet: bool = False
    returned_drop: bytes | None = None

    def text(self, *, strip_ansi: bool = False) -> str:
        """Decode caller data, optionally removing ANSI CSI and OSC commands."""
        data = _payload(self.transcript) if self.telnet else self.transcript
        if strip_ansi:
            data = re.sub(rb"\x1b(?:\[[0-?]*[ -/]*[@-~]|\][^\x07\x1b]*(?:\x07|\x1b\\))", b"", data)
        return data.decode(self.encoding, errors="replace")


def _payload(wire: bytes) -> bytes:
    """Remove Telnet commands and unquote escaped data without negotiating."""
    data = bytearray()
    suboption = False
    i = 0
    while i < len(wire):
        byte = wire[i]
        i += 1
        if byte == 255:
            if i == len(wire):
                break
            command = wire[i]
            i += 1
            if command != 255:
                if 251 <= command <= 254:
                    i += 1
                elif command in (240, 250):
                    suboption = command == 250
                continue
        if not suboption:
            data.append(byte)
    return bytes(data)


class CallerError(Exception):
    """A scripted exchange failed. Inspect prompt and result for diagnostics."""

    def __init__(self, prompt: bytes | None, result: DoorRun):
        self.prompt = prompt
        self.result = result
        target = f"prompt {prompt!r}" if prompt is not None else "process exit"
        super().__init__(f"waiting for {target}, exit {result.returncode}, "
                         f"last bytes {result.transcript[-256:]!r}, stderr {result.stderr[-256:]!r}")


class CallerTimeout(CallerError, TimeoutError):
    """The session exceeded its time budget. The door process has been reaped."""


def _launch(command: Sequence[str | os.PathLike[str]], stream: socket.socket,
            cwd: Path, env: dict[str, str], out: int, err: int) -> subprocess.Popen[bytes]:
    if sys.platform == "win32":
        # Limit inheritance to this caller, even during simultaneous launches.
        startup = subprocess.STARTUPINFO(lpAttributeList={"handle_list": [stream.fileno()]})
        stream.set_inheritable(True)
        try:
            return subprocess.Popen(command, startupinfo=startup, close_fds=True, cwd=cwd,
                                    env=env, stdin=subprocess.DEVNULL, stdout=out, stderr=err)
        finally:
            stream.set_inheritable(False)
    return subprocess.Popen(command, pass_fds=(stream.fileno(),), cwd=cwd, env=env,
                            stdin=subprocess.DEVNULL, stdout=out, stderr=err)


@dataclass(frozen=True, slots=True)
class Reply:
    """Signal a matched prompt, wait for permission, then send paced bytes."""

    data: bytes
    delay: float = 0
    interval: float = 0
    signal: Event | None = None
    wait_for: Event | None = None
    half_close: bool = False

    def __post_init__(self) -> None:
        if not isinstance(self.data, bytes):
            raise TypeError("reply data must be bytes")
        if any(not math.isfinite(t) or t < 0 for t in (self.delay, self.interval)):
            raise ValueError("delay and interval must be finite nonnegative seconds")
        for event in (self.signal, self.wait_for):
            if event is not None and not isinstance(event, Event):
                raise TypeError("supply threading.Event for synchronization")

    def _send(self, peer: socket.socket, end: float) -> None:
        def remaining() -> float:
            left = end - time.monotonic()
            if left <= 0:
                raise TimeoutError
            return left

        if self.signal is not None:
            self.signal.set()
        if self.wait_for is not None and not self.wait_for.wait(remaining()):
            raise TimeoutError
        if self.delay:
            time.sleep(min(self.delay, remaining()))
        if not self.interval:
            peer.settimeout(remaining())
            peer.sendall(self.data)
            return
        for index in range(len(self.data)):
            if index:
                time.sleep(min(self.interval, remaining()))
            peer.settimeout(remaining())
            peer.sendall(self.data[index:index + 1])


def _exchange(child: subprocess.Popen[bytes], stream: socket.socket, peer: socket.socket,
              steps: deque[tuple[bytes, bytes | Reply | None]], end: float, transcript: bytearray) -> None:
    # Keep the launcher's Winsock handle live while the child flushes output.
    if sys.platform != "win32":
        stream.close()
    start = 0
    while True:
        remaining = end - time.monotonic()
        if remaining <= 0:
            raise TimeoutError
        if steps:
            prompt, keys = steps[0]
            offset = transcript.find(prompt, start)
            if offset >= 0:
                start = offset + len(prompt)
                if keys is None:
                    peer.close()
                    steps.popleft()
                    break
                if isinstance(keys, Reply):
                    keys._send(peer, end)
                    if keys.half_close:
                        peer.shutdown(socket.SHUT_WR)
                elif keys:
                    peer.settimeout(remaining)
                    peer.sendall(keys)
                steps.popleft()
                continue
            # Only the tail can contain the beginning of a split prompt.
            start = max(start, len(transcript) - len(prompt) + 1)
        if child.poll() is not None:
            stream.close()
        peer.settimeout(min(remaining, 0.05))
        try:
            data = peer.recv(8192)
        except TimeoutError:
            continue
        except ConnectionResetError:
            break
        if not data:
            break
        transcript.extend(data)
    child.wait(timeout=max(0, end - time.monotonic()))


def run_door(command: Sequence[str | os.PathLike[str]],
             steps: Iterable[tuple[bytes, bytes | Reply | None]] = (), *,
             cwd: str | os.PathLike[str] | None = None,
             env: Mapping[str, str] | None = None, timeout: float = 12,
             user: str = "Ada", user_id: str | None = None, node: int = 1,
             security: int = 42, columns: int = 80, rows: int = 25,
             ansi: bool = False, encoding: str = "IBM437",
             drop_format: str = "bbsdev", extensions: Sequence[str] = (),
             continuations: Sequence[str] = (), user_number: int | None = None) -> DoorRun:
    """Launch a fresh process with a loopback socket and a private drop file.

    With drop_format="door32", use {drop} and {handle} as whole arguments
    for the type-2 DOOR32.SYS path and inherited socket number.
    A blank user_id writes an empty account line. None uses the node.
    Extensions append CP437 lines. Reply supports timed and synchronized sends.

    Wait for each literal byte prompt in order, then send the response bytes.
    None as the last response disconnects. One timeout covers the exchange
    and process exit. Inspect returncode even when all prompts matched.
    By default all files live in a disposable working directory. Supply cwd
    for fixtures or to inspect saved game data. env adds child-only variables.
    """
    if isinstance(command, (str, bytes)) or not command:
        raise ValueError("supply an executable and arguments as a sequence")
    if not math.isfinite(timeout) or timeout <= 0:
        raise ValueError("timeout must be positive and finite")
    script = deque(steps)
    for index, (prompt, keys) in enumerate(script):
        if not isinstance(prompt, bytes) or not isinstance(keys, (bytes, Reply, type(None))):
            raise TypeError("use byte prompts and byte responses, Reply or None")
        if (keys is None or isinstance(keys, Reply) and keys.half_close) and index + 1 != len(script):
            raise ValueError("disconnect must be the last step")
    if drop_format not in ("bbsdev", "doordrop", "door32", "gap", "wildcat"):
        raise ValueError("choose bbsdev, doordrop, door32, gap or wildcat")
    telnet = drop_format == "door32"
    door_sys = drop_format in ("gap", "wildcat")
    if isinstance(extensions, (bytes, str)) or (extensions and not telnet):
        raise ValueError("extensions require a sequence of DOOR32 lines")
    if any(not isinstance(line, str) or any(c in line for c in "\r\n\0") for line in extensions):
        raise ValueError("supply single lines without CR, LF or NUL")
    if isinstance(continuations, (str, bytes)) or (continuations and not door_sys):
        raise ValueError("continuations require a sequence of DOOR.SYS lines")
    if any(not isinstance(line, str) or "," not in line or len(line) > 254
           or any(c in line for c in "\r\n\0\x1a") for line in continuations):
        raise ValueError("each continuation must be a single comma-separated line")
    if len(continuations) > (12 if drop_format == "wildcat" else 33):
        raise ValueError("DOOR.SYS exceeds 64 lines")
    if user_number is not None and (drop_format != "doordrop" or type(user_number) is not int
                                    or not 0 <= user_number <= 2147483647):
        raise ValueError("user_number requires DOORDROP and an account in 0..2147483647")
    if user_id is None:
        user_id = str(node) if telnet or door_sys else f"ID-{node}"
    if drop_format == "doordrop":
        if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.-]{0,63}", user_id):
            raise ValueError("invalid DOORDROP key")
        if type(security) is not int or security > 99 or len(("USER_REALNAME=" + user).encode()) > 255:
            raise ValueError("invalid DOORDROP level or name")
    if door_sys:
        if encoding != "IBM437" or columns != 80:
            raise ValueError("DOOR.SYS uses IBM437 and 80 columns")
        if not user_id.isascii() or not user_id.isdecimal() or len(user_id) > 254:
            raise ValueError("DOOR.SYS requires a numeric account of up to 254 digits")
        if cwd is not None and "{drop}" not in command:
            raise ValueError("pass {drop} to locate DOOR.SYS outside cwd")
    if telnet:
        if encoding != "IBM437" or (columns, rows) != (80, 25):
            raise ValueError("DOOR32 uses IBM437 and has no size fields")
        if user_id != "" and (not user_id.isascii() or not user_id.isdecimal()
                              or int(user_id) > 2147483647):
            raise ValueError("DOOR32 requires a blank account or a number in 0..2147483647")
        if cwd is not None and "{drop}" not in command:
            raise ValueError("pass {drop} to locate DOOR32.SYS outside cwd")
    for text in ((user,) if telnet else (user, user_id)):
        if not text or text != text.strip() or any(ord(c) < 32 or 127 <= ord(c) < 160 for c in text):
            raise ValueError("use nonempty single-line caller fields without surrounding whitespace")
    for value, minimum in ((node, 1), (security, 0), (columns, 1), (rows, 1)):
        if type(value) is not int or not minimum <= value <= 65535:
            raise ValueError("invalid node, security level or terminal dimensions")
    if encoding not in ("IBM437", "UTF-8"):
        raise ValueError("encoding must be IBM437 or UTF-8")

    with (tempfile.TemporaryDirectory() as directory,
          socket.create_server(("127.0.0.1", 0)) as listener,
          socket.create_connection(listener.getsockname(), timeout=timeout) as peer,
          listener.accept()[0] as stream,
          tempfile.TemporaryFile() as out, tempfile.TemporaryFile() as err):
        root = Path(directory).resolve()
        if door_sys:
            path = root / "door.sys"
            lines = [
                f"COM0:SOCKET{stream.fileno()}", "38400", "8N1", str(node), "N",
                "Y", "Y", "Y", "Y", user, "Test Lab", "", "", "", str(security),
                "1", "01/01/24", "2700", "45", "GR" if ansi else "NG", str(rows),
                "N", "0", "Z", "01/01/30", user_id, "Z", "0", "0", "0", "0",
            ]
            lines[23:23] = continuations
            if drop_format == "wildcat":
                lines += ["01/01/80", "main", "general", "Operator", user, "23:59",
                          "Y", "N", "Y", "0", "0", "01/01/24", "12:00", "11:00",
                          "0", "0", "0", "0", "Fixture", "0", "0"]
            record = ("\r\n".join(lines) + "\r\n").encode("cp437")
        elif drop_format == "doordrop":
            path = root / "DOORDROP.INI"
            record = (
                "[file]\nFILE_TIME=2026-01-01T00:00:00Z\nFILE_UTF8=1\n"
                f"[system]\nSYS_SOFTWARE=Fixture\nSYS_NODE_NUM={node}\nSYS_OP=Operator\nSYS_NAME=Example BBS\n"
                f"[comm]\nCOMM_TYPE=socket\nCOMM_HANDLE={stream.fileno()}\n"
                f"COMM_CHARSET={'CP437' if encoding == 'IBM437' else encoding}\n"
                f"[user]\nUSER_ALIAS={user}\nUSER_REALNAME={user}\nUSER_KEY={user_id}\n"
                f"USER_NUMBER={node if user_number is None else user_number}\n"
                f"[terminal]\nTERM_TYPE={'ansi' if ansi else 'ascii'}\nTERM_ROWS={rows}\nTERM_COLS={columns}\n"
                f"[session]\nTIME_LEFT=2700\nLOCAL_DISPLAY=0\n[x-sbbs]\nX_SBBS_LEVEL={security}\n"
            ).encode()
        elif telnet:
            path = root / "door32.sys"
            record = (
                f"2\r\n{stream.fileno()}\r\n38400\r\nExample BBS\r\n{user_id}\r\n"
                f"{user}\r\n{user}\r\n{security}\r\n45\r\n{int(ansi)}\r\n{node}\r\n"
            ).encode("cp437") + b"".join(line.encode("cp437") + b"\r\n" for line in extensions)
        else:
            path = root / "BBSDEV.DRP"
            record = (
                f"1.0\nsocket\n{stream.fileno()}\n{user}\n{user_id}\n{columns}\n{rows}\n"
                f"{'Y' if ansi else 'N'}\nN\n1.332\n\n{encoding}\nen-US\n"
                f"Example BBS\nFixture\nOperator\n{security}\n{node}\nN\n"
            ).encode()
            if len(record) >= 4096:
                raise ValueError("BBSDEV record too long")
        if telnet or door_sys:
            arguments = {"{drop}": str(path), "{handle}": str(stream.fileno())}
            command = [arguments.get(arg, arg) if isinstance(arg, str) else arg for arg in command]
        path.write_bytes(record)
        environment = os.environ.copy()
        for key in ("BBS", "TASK", "RA", "SBBSNNUM", "DORINFO", "DOOR", "PCBOARD",
                    "DOORDROP_INI", "OPENDOORS_TELNET_BINARY"):
            environment.pop(key, None)
        if env:
            environment.update(env)
        environment["OPENDOORS_LOCAL_DISPLAY"] = "off"
        if telnet or door_sys or drop_format == "doordrop":
            environment.pop("BBSDEV_DRP", None)
            if drop_format == "doordrop":
                environment["DOORDROP_INI"] = str(path)
        else:
            environment["BBSDEV_DRP"] = str(path)
        transcript = bytearray()
        end = time.monotonic() + timeout
        child = _launch(command, stream, root if cwd is None else Path(cwd), environment, out.fileno(), err.fileno())
        failure = None
        try:
            _exchange(child, stream, peer, script, end, transcript)
        except (OSError, subprocess.TimeoutExpired) as exc:
            failure = exc
        finally:
            if child.poll() is None:
                child.kill()
            child.wait()
        out.seek(0)
        err.seek(0)
        returned = path.read_bytes() if path.is_file() and not path.is_symlink() else None
        result = DoorRun(child.returncode, bytes(transcript), out.read(), err.read(),
                         encoding, telnet, returned)
        pending = script[0][0] if script else None
        if isinstance(failure, (TimeoutError, subprocess.TimeoutExpired)):
            raise CallerTimeout(pending, result) from failure
        if failure or script:
            raise CallerError(pending, result) from failure
        return result
