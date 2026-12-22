"""Exercise the installed SDK examples as a BBS or a local user."""
from pathlib import Path
import subprocess
import sys
import tempfile
import time

from remote import clean_env, launch, receive, until


def hello(directory, program, case):
    if case == "remote":
        with launch(directory, [program], user="Ada") as peer:
            greeting = b"Hello, Ada!\r\nPress any key to return to the BBS.\r\n"
            actual = receive(peer, len(greeting))
            if actual != greeting:
                raise AssertionError(actual)
            peer.sendall(b"x")
    else:
        env = clean_env()
        env.pop("OPENDOORS_LOCAL_DISPLAY", None)
        args = ["--help"] if case == "help" else ["--local", "--silent"]
        child = subprocess.run([program, *args], input=b"x", cwd=directory, env=env,
                               timeout=5, capture_output=True, check=True)
        expected = b"--local" if case == "help" else b"Press any key"
        if expected not in child.stdout:
            raise AssertionError(child)


def binary(directory, program, case):
    errors = {"oversize": b"frame length", "mode_change": b"Telnet BINARY",
              "timeout": b"timed out"}
    args = [program]
    if case == "mode_change":
        args.extend(["--drop", "door32.sys", "--telnet-binary", "both"])
    with launch(directory, args, telnet=case == "mode_change", timeout=14,
                expected=int(case in errors), error_text=errors.get(case, b"")) as peer:
        greeting = until(peer, b"ODBIN1")
        if case == "mode_change":
            peer.sendall(b"\xff\xfb\x05")
            until(peer, b"\xff\xfe\x05")
            peer.sendall(b"\xff\xfa\x05\x00\xff\xf0\0\x01X")
            return
        if greeting != b"ODBIN1":
            raise AssertionError(greeting)
        if case == "oversize":
            peer.sendall(b"\x10\x01")
            return
        if case == "timeout":
            peer.sendall(b"\0")
            return
        payload = {"empty": b"", "maximum": bytes(range(256)) * 16,
                   "split": b"\x00\xff\r\x00\x1b[A\x80\r\n"}[case]
        frame = len(payload).to_bytes(2, "big") + payload
        if case == "split":
            for b in frame:
                peer.sendall(bytes([b]))
                time.sleep(0.005)
        else:
            peer.sendall(frame)
        if receive(peer, len(frame)) != frame:
            raise AssertionError("echo differs from original frame")


def ski(directory, program, case):
    path = directory / "ski-rust.tsv"
    if case == "corrupt":
        path.write_bytes(b"SKI2\n11\ttruncated")
        with launch(directory, [program], expected=1, error_text=b"score record"):
            pass
        assert path.read_bytes() == b"SKI2\n11\ttruncated"
        return
    ansi = case == "ansi"
    with launch(directory, [program], ansi=ansi, user="Ada") as peer:
        start = until(peer, b"Score 0  Player 20")
        assert (b"\x1b[" in start) == ansi, start
        peer.sendall(b"\x1b[D" if ansi else b"a")
        if case == "load":
            for _ in range(45):
                peer.sendall(b"x" * 4)
                time.sleep(.01)
            peer.settimeout(.2)
        until(peer, b"Score 2  Player 19")
        peer.settimeout(5)
        peer.sendall(b"q")
        until(peer, b"Final score ")
    data = path.read_bytes()
    header, row = data.splitlines()
    points, name, played = row.split(b"\t")
    assert header == b"SKI2" and points.isdigit() and name == b"Ada" and played.isdigit(), data
    with launch(directory, [program], ansi=ansi, user="Bob") as peer:
        assert b"Ada" in until(peer, b"Steer")
        peer.sendall(b"a" * 30)
        until(peer, b"Off the course!")
        until(peer, b"Final score ")
    assert path.read_bytes().startswith(data) and b"\tBob\t" in path.read_bytes()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        program, case = sys.argv[1:]
        test = {"ski": ski, "hello": hello, "binary": binary}[Path(program).stem]
        test(Path(work).resolve(), program, case)
