"""Run installed-SDK examples with disposable BBS files and loopback callers."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import socket
import struct
import subprocess
import tempfile
import time
import unittest

RUST = Path(__file__).resolve().parents[1]
SUFFIX = ".exe" if os.name == "nt" else ""
BIN = RUST / "target/debug/examples"
NATIVE = None
EXTENDED = False


def clean_env():
    env = os.environ.copy()
    for name in ("BBSDEV_DRP", "BBS", "TASK", "RA", "SBBSNNUM", "DORINFO", "DOOR", "PCBOARD"):
        env.pop(name, None)
    return env


class Examples(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name).resolve()

    def command(self, program):
        return [NATIVE if program == "C" else BIN / (program + SUFFIX)]

    def launch(self, program, steps, *, user="Ada", node=1, ansi=False, fail=False,
               telnet=False, encoding="IBM437"):
        args = self.command(program)
        with socket.create_server(("127.0.0.1", 0)) as listener, \
                socket.create_connection(listener.getsockname()) as peer:
            stream, _ = listener.accept()
            with stream:
                path = self.root / f"node-{node}.drp"
                path.write_text(
                    f"1.0\nsocket\n{stream.fileno()}\n{user}\nID-{node}\n80\n25\n"
                    f"{'Y' if ansi else 'N'}\nN\n1.332\n\n{encoding}\nen-US\n"
                    f"Example BBS\nFixture\nOperator\n42\n{node}\nN\n", encoding="utf-8")
                env = dict(clean_env(), BBSDEV_DRP=str(path), OPENDOORS_LOCAL_DISPLAY="off")
                if telnet:
                    del env["BBSDEV_DRP"]
                    (self.root / "door32.sys").write_text(
                        f"2\n{stream.fileno()}\n38400\nBBS\n17\nAda\nAda\n42\n60\n1\n3\n",
                        encoding="ascii")
                    args.extend(["--drop", "door32.sys", "--telnet-binary", "both"])
                if os.name == "nt":
                    stream.set_inheritable(True)
                    handles = {"close_fds": False}
                else:
                    handles = {"pass_fds": (stream.fileno(),)}
                child = subprocess.Popen(args, cwd=self.root, env=env,
                                         stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                         stderr=subprocess.PIPE, **handles)
            transcript = bytearray()
            limit = time.monotonic() + 12
            start = 0
            try:
                for prompt, keys in steps:
                    while prompt not in transcript[start:]:
                        peer.settimeout(max(0.05, limit - time.monotonic()))
                        part = peer.recv(8192)
                        if not part or time.monotonic() >= limit:
                            raise TimeoutError(prompt)
                        transcript.extend(part)
                    start = transcript.index(prompt, start) + len(prompt)
                    if keys:
                        peer.sendall(keys)
                output = child.communicate(timeout=max(0.1, limit - time.monotonic()))
            except (OSError, subprocess.TimeoutExpired) as error:
                child.kill()
                output = child.communicate()
                self.fail(f"{args} node {node} {error!r} exit {child.returncode} "
                          f"{output!r} last bytes {transcript[-600:]!r}")
            self.assertEqual(child.returncode != 0, fail, (program, child.returncode, output))
            return bytes(transcript), output[1]

    def test_hello(self):
        text, _ = self.launch("hello", [(b"Press any key", b"x")])
        self.assertIn(b"Hello, Ada!", text)
        if os.name != "nt":
            env = clean_env()
            env.pop("OPENDOORS_LOCAL_DISPLAY", None)
            local = subprocess.run([*self.command("hello"), "--local", "--silent"],
                                   input=b"x", env=env, cwd=self.root,
                                   capture_output=True, timeout=5, check=True)
            self.assertIn(b"Press any key", local.stdout)

    def test_terminal(self):
        for ansi in (False, True):
            wire, _ = self.launch("terminal", [(b"Press a key", b"q"),
                                              (b"Remote: Char('q')", b"")], ansi=ansi)
            self.assertIn(b"80x25", wire)
            self.assertIn(b"8-bit: true", wire)
            self.assertEqual(b"\x1b[" in wire, ansi)

    def test_configured(self):
        (self.root / "door.cfg").write_text("Greeting Good morning\n", encoding="ascii")
        wire, _ = self.launch("configured", [(b"Good morning, Ada!", b"")])
        self.assertIn(b"Good morning, Ada!", wire)

    def test_operator(self):
        wire, _ = self.launch("operator", [(b"Operator callbacks ready", b"")])
        self.assertNotIn(b"Status panel", wire)

    def test_bitmap(self):
        wire, _ = self.launch("bitmap", [(b"Operator graphics unavailable", b"")])
        self.assertIn(b"Operator graphics unavailable", wire)

    def test_binary(self):
        # A length-prefixed binary echo, including terminal control bytes.
        data = b"\x00\xff\r\x00\x1b[A\x80\r\n"
        frame = len(data).to_bytes(2, "big") + data
        wire, _ = self.launch("binary", [(b"ODBIN1", frame), (frame, b"")])
        self.assertEqual(wire, b"ODBIN1" + frame)
        _, err = self.launch("binary", [(b"ODBIN1", b"\xff\xff")], fail=True)
        self.assertIn(b"frame length", err)
        # A STATUS report can supersede the initial BINARY fallback during
        # a read. Stop before echoing a frame under the wrong assumptions.
        reply = b"\xff\xfa\x05\x00\xff\xf0"
        _, err = self.launch("binary", [(b"ODBIN1", b"\xff\xfb\x05"),
                                        (b"\xff\xfe\x05", reply + b"\0\x01X")],
                             telnet=True, fail=True)
        self.assertIn(b"bidirectional Telnet BINARY", err)

    def test_ski(self):
        for ansi in (False, True):
            text, _ = self.launch("ski", [(b"Steer", b"\x1b[D"), (b"Score 2", b"q"),
                                          (b"Final score", b"")], ansi=ansi)
            self.assertIn(b"Player 19", text)
            self.assertEqual(b"\x1b[" in text, ansi)
        text, _ = self.launch("ski", [(b"Score 1", b"q"), (b"Final score", b"")])
        self.assertIn(b"Ada", text)
        self.assertFalse((self.root / "skigame.dat").exists())
        self.assertTrue((self.root / "ski-rust.tsv").read_bytes().startswith(b"SKI1\n"))

    def add(self):
        self.launch("vote", [(b"[E]xit", b"AFruit?\rApple\rPear\r\rNY"),
                             (b"Question saved", b"E")])
        self.assertEqual((self.root / "vote.qst").stat().st_size, 664)
        self.assertTrue((self.root / "VOTE.SYN").exists())

    def cast(self, node):
        return self.launch("vote", [(b"[E]xit", b"V1\r2\r"), (b"Vote recorded", b"E")],
                           node=node, user=f"Voter {node}")

    def test_vote(self):
        self.add()
        with ThreadPoolExecutor(2) as workers:
            list(workers.map(self.cast, (2, 3)))
        self.launch("vote", [(b"[E]xit", b"V1\r"), (b"Already voted", b"R1\r"),
                             (b"Total 2", b"E")], node=4, user="Voter 2")
        users = (self.root / "vote.usr").read_bytes()
        self.assertEqual(len(users), 3 * 236)
        self.assertEqual([users[i+36] for i in range(0, len(users), 236)], [0, 1, 1])
        data = (self.root / "vote.qst").read_bytes()
        self.assertEqual(struct.unpack_from("<I", data, 560), (2,))
        self.assertEqual(struct.unpack_from("<I", data, 616), (2,))

    def test_vote_errors(self):
        for path in ("vote.usr", "vote.qst"):
            record = self.root / path
            record.write_bytes(b"truncated")
            _, err = self.launch("vote", [], fail=True)
            self.assertIn(b"record", err)
            self.assertEqual(record.read_bytes(), b"truncated")
            record.unlink()
        self.add()
        # A colliding temporary directory forces a failed replacement on every OS.
        (self.root / "vote.qst.new").mkdir()
        old = (self.root / "vote.qst").read_bytes()
        self.launch("vote", [(b"[E]xit", b"V1\r1\r")], fail=True)
        self.assertEqual(old, (self.root / "vote.qst").read_bytes())
        self.assertEqual((self.root / "vote.usr").read_bytes()[36], 0)

    def test_extended_contention(self):
        if not EXTENDED:
            self.skipTest("use --extended to exercise eight concurrent callers")
        self.add()
        with ThreadPoolExecutor(8) as workers:
            list(workers.map(self.cast, range(2, 10)))
        self.assertEqual(struct.unpack_from("<I", (self.root / "vote.qst").read_bytes(), 616), (8,))
        self.assertEqual((self.root / "vote.usr").stat().st_size, 9 * 236)

    def test_c_vote(self):
        if not NATIVE:
            self.skipTest("pass --c-vote for real native interoperability")
        self.add()
        self.launch("C", [(b"option of your choice", b"V1"), (b"Enter answer number", b"1\r"),
                          (b"TOTAL: 1", b"\r\rE")], user="Bert", node=2)
        self.launch("vote", [(b"[E]xit", b"V1\r"), (b"Already voted", b"R1\r"),
                             (b"Total 1", b"E")], user="Bert", node=3)
        self.cast(4)
        self.launch("C", [(b"option of your choice", b"R1"), (b"TOTAL: 2", b"\rQE")],
                    user="Voter 4", node=5)
        self.assertEqual((self.root / "vote.usr").stat().st_size, 3 * 236)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--c-vote", type=Path)
    parser.add_argument("--extended", action="store_true")
    parser.add_argument("--bin", type=Path, default=BIN)
    args, rest = parser.parse_known_args()
    NATIVE = args.c_vote.resolve() if args.c_vote else None
    BIN = args.bin.resolve()
    EXTENDED = args.extended
    unittest.main(argv=[__file__, *rest], verbosity=2)
