"""Script a disposable BBSDEV caller against a door executable in any language."""

from collections import deque
from collections.abc import Iterable, Mapping, Sequence
from dataclasses import dataclass
import math
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time

__all__ = ["run_door", "DoorRun", "CallerError", "CallerTimeout"]


@dataclass(frozen=True, slots=True)
class DoorRun:
    """Process status, bytes received by the caller and separate diagnostics."""

    returncode: int
    transcript: bytes
    stdout: bytes
    stderr: bytes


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


def _exchange(child: subprocess.Popen[bytes], stream: socket.socket, peer: socket.socket,
              steps: deque[tuple[bytes, bytes | None]], end: float, transcript: bytearray) -> None:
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
                if keys:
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
             steps: Iterable[tuple[bytes, bytes | None]] = (), *,
             cwd: str | os.PathLike[str] | None = None,
             env: Mapping[str, str] | None = None, timeout: float = 12,
             user: str = "Ada", user_id: str | None = None, node: int = 1,
             security: int = 42, columns: int = 80, rows: int = 25,
             ansi: bool = False, encoding: str = "IBM437") -> DoorRun:
    """Launch a fresh process with a raw loopback socket and a BBSDEV record.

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
        if not isinstance(prompt, bytes) or not isinstance(keys, (bytes, type(None))):
            raise TypeError("use byte prompts and byte responses or None")
        if keys is None and index + 1 != len(script):
            raise ValueError("disconnect must be the last step")
    if user_id is None:
        user_id = f"ID-{node}"
    for text in (user, user_id):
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
        path = root / "BBSDEV.DRP"
        record = (
            f"1.0\nsocket\n{stream.fileno()}\n{user}\n{user_id}\n{columns}\n{rows}\n"
            f"{'Y' if ansi else 'N'}\nN\n1.332\n\n{encoding}\nen-US\n"
            f"Example BBS\nFixture\nOperator\n{security}\n{node}\nN\n"
        ).encode()
        if len(record) >= 4096:
            raise ValueError("BBSDEV record too long")
        path.write_bytes(record)
        environment = os.environ.copy()
        for key in ("BBS", "TASK", "RA", "SBBSNNUM", "DORINFO", "DOOR", "PCBOARD",
                    "DOORDROP_INI", "OPENDOORS_TELNET_BINARY"):
            environment.pop(key, None)
        if env:
            environment.update(env)
        environment.update(BBSDEV_DRP=str(path), OPENDOORS_LOCAL_DISPLAY="off")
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
        result = DoorRun(child.returncode, bytes(transcript), out.read(), err.read())
        pending = script[0][0] if script else None
        if isinstance(failure, (TimeoutError, subprocess.TimeoutExpired)):
            raise CallerTimeout(pending, result) from failure
        if failure or script:
            raise CallerError(pending, result) from failure
        return result
