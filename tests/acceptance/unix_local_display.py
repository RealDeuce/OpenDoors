"""Exercise the optional operator display over a PTY and a caller socket."""

import os
from pathlib import Path
import pty
import select
import socket
import subprocess
import sys
import tempfile
import time


def read_until(fd, expected, timeout=5):
    result = bytearray()
    end = time.monotonic() + timeout
    while expected not in result:
        ready, _, _ = select.select([fd], [], [], max(end - time.monotonic(), 0))
        if not ready:
            raise AssertionError(f"Missing {expected!r} in {result[-500:]!r}")
        data = os.read(fd, 8192)
        if not data:
            raise AssertionError(f"EOF before {expected!r}: {result[-500:]!r}")
        result += data
    return bytes(result)


def socket_session(door, helper, cwd, crash_marker=None):
    env = dict(os.environ, OPENDOORS_LOCAL_DISPLAY="tty",
               OPENDOORS_LOCAL_DISPLAY_HELPER=str(helper))
    master, slave = pty.openpty()
    caller, door_end = socket.socketpair()
    try:
        with subprocess.Popen(
            [door, str(door_end.fileno())], stdin=subprocess.DEVNULL,
            stdout=slave, stderr=subprocess.PIPE, pass_fds=(door_end.fileno(),),
            env=env, cwd=cwd,
        ) as process:
            door_end.close()
            try:
                wire = read_until(caller.fileno(), b"CALLER-READY")
                if crash_marker is None:
                    read_until(master, "LOCAL-ONLY:\u2502".encode())
                else:
                    deadline = time.monotonic() + 5
                    while not crash_marker.is_file() and time.monotonic() < deadline:
                        time.sleep(0.01)
                    assert crash_marker.is_file(), "Display helper never started"
                caller.sendall(b"x")
                wire += read_until(caller.fileno(), b"CALLER-DONE")
                assert b"LOCAL-ONLY" not in wire, wire
                assert process.wait(timeout=5) == 0, process.stderr.read()
            finally:
                if process.poll() is None:
                    process.kill()
    finally:
        caller.close()
        door_end.close()
        os.close(master)
        os.close(slave)


def stdio_session(door, helper, cwd, crash_marker):
    env = dict(os.environ, OPENDOORS_LOCAL_DISPLAY="tty",
               OPENDOORS_LOCAL_DISPLAY_HELPER=str(helper))
    master, slave = pty.openpty()
    try:
        with subprocess.Popen(
            [door, "-"], stdin=subprocess.PIPE, stdout=slave,
            stderr=subprocess.PIPE, env=env, cwd=cwd,
        ) as process:
            try:
                wire = read_until(master, b"CALLER-READY")
                process.stdin.write(b"x")
                process.stdin.flush()
                wire += read_until(master, b"CALLER-DONE")
                assert b"LOCAL-ONLY" not in wire, wire
                assert process.wait(timeout=5) == 0, process.stderr.read()
                assert not crash_marker.is_file(), "TTY helper shared the caller terminal"
            finally:
                if process.poll() is None:
                    process.kill()
    finally:
        os.close(master)
        os.close(slave)


def main():
    door, helper = (str(Path(arg).resolve()) for arg in sys.argv[1:])
    with tempfile.TemporaryDirectory() as temp:
        socket_session(door, helper, temp)
        marker = Path(temp) / "helper-started"
        crashing = Path(temp) / "crashing-helper"
        crashing.write_text("#!/bin/sh\nprintf started > helper-started\nkill -KILL $$\n")
        crashing.chmod(0o700)
        stdio_session(door, crashing, temp, marker)
        socket_session(door, crashing, temp, marker)


if __name__ == "__main__":
    main()
