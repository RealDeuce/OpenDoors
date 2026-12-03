"""Exercise the optional operator display over a PTY and a caller socket."""

import fcntl
import os
from pathlib import Path
import pty
import select
import shlex
import shutil
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import termios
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


def local_session(door, helper, cwd, scenario="local", crash_pid=None):
    env = dict(os.environ, TERM="xterm")
    if helper is None:
        env.pop("OPENDOORS_LOCAL_DISPLAY", None)
        env.pop("OPENDOORS_LOCAL_DISPLAY_HELPER", None)
    else:
        env.update(OPENDOORS_LOCAL_DISPLAY="tty", OPENDOORS_LOCAL_DISPLAY_HELPER=str(helper))
    master, slave = pty.openpty()
    try:
        fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", 24, 80, 0, 0))
        original = termios.tcgetattr(slave)
        with subprocess.Popen(
            [door, scenario], stdin=slave, stdout=slave, stderr=subprocess.PIPE,
            env=env, cwd=cwd,
        ) as process:
            try:
                if scenario == "local-spawn":
                    read_until(master, b"CHILD-READY")
                    assert termios.tcgetattr(slave) == original, "Spawn inherited the helper's terminal settings"
                    os.write(master, b"child\n")
                read_until(master, "LOCAL-ONLY:\u2502".encode())
                if crash_pid is None:
                    os.write(master, b"x\x1b[A")
                    read_until(master, b"LOCAL-KEYS-OK")
                else:
                    os.kill(int(crash_pid.read_text()), signal.SIGKILL)
                assert process.wait(timeout=5) == 0, process.stderr.read()
                assert termios.tcgetattr(slave) == original, "Terminal settings changed"
            finally:
                if process.poll() is None:
                    process.kill()
    finally:
        os.close(master)
        os.close(slave)


def main():
    door, helper = (str(Path(arg).resolve()) for arg in sys.argv[1:])
    with tempfile.TemporaryDirectory() as temp:
        bundle = Path(temp) / "door bundle"
        bundle.mkdir()
        bundled_door = bundle / "door"
        shutil.copy2(door, bundled_door)
        shutil.copy2(helper, bundle / "opendoors-local-display")
        launcher = Path(temp) / "launch-door"
        launcher.symlink_to(bundled_door)
        local_session(launcher, None, temp)
        local_session(door, helper, temp)
        local_session(door, helper, temp, "local-spawn")
        helper_pid = Path(temp) / "helper-pid"
        watched = Path(temp) / "watched-helper"
        watched.write_text("#!/bin/sh\nprintf '%s' \"$$\" > helper-pid\n"
                           + f"exec {shlex.quote(helper)} \"$@\"\n")
        watched.chmod(0o700)
        local_session(door, watched, temp, "local-close", helper_pid)
        socket_session(door, helper, temp)
        marker = Path(temp) / "helper-started"
        crashing = Path(temp) / "crashing-helper"
        crashing.write_text("#!/bin/sh\nprintf started > helper-started\nkill -KILL $$\n")
        crashing.chmod(0o700)
        stdio_session(door, crashing, temp, marker)
        socket_session(door, crashing, temp, marker)


if __name__ == "__main__":
    main()
