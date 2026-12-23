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
        if program.startswith("ex_"):
            return [NATIVE.with_name(program + SUFFIX)]
        return [NATIVE if program == "C" else BIN / (program + SUFFIX)]

    def launch(self, program, steps, *, user="Ada", node=1, ansi=False, fail=False,
               telnet=False, encoding="IBM437", status=0):
        args = self.command(program)
        with socket.create_server(("127.0.0.1", 0)) as listener, \
                socket.create_connection(listener.getsockname()) as peer, \
                listener.accept()[0] as stream:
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
            if os.name == "nt":
                # Keep the launcher's socket alive until the peer has received
                # the final prompt. Winsock teardown can reset the last handle
                # when the door exits with output still in flight.
                stream.set_inheritable(False)
            else:
                stream.close()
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
            if fail:
                self.assertNotEqual(child.returncode, 0, (program, output))
            else:
                self.assertEqual(child.returncode, status, (program, output))
            return bytes(transcript), output[1]

    def test_hello(self):
        text, _ = self.launch("hello", [(b"Press any key to return to the BBS!", b"x")])
        self.assertIn(b"Hello world! This is a very simple OpenDoors program.", text)
        if os.name != "nt":
            env = clean_env()
            env.pop("OPENDOORS_LOCAL_DISPLAY", None)
            local = subprocess.run([*self.command("hello"), "--local", "--silent"],
                                   input=b"x", env=env, cwd=self.root,
                                   capture_output=True, timeout=5, check=True)
            self.assertIn(b"Press any key", local.stdout)

    def test_c_screens(self):
        if not NATIVE or not NATIVE.with_name("ex_ski" + SUFFIX).exists():
            self.skipTest("supply --c-vote from a build of the native examples")
        for ansi in (False, True):
            for name, steps, status in [
                ("hello", [(b"BBS!", b"x")], 0),
                ("ski", [(b"[E] to Exit:", b"E"), (b"Goodbye from SKIGAME!", b"")], 10),
                ("vote", [(b"option of your choice", b"AFruit?\rApple\rPear\r\rNNE"),
                          (b"Returning to BBS", b"")], 0),
            ]:
                with self.subTest(program=name, ansi=ansi):
                    expected, _ = self.launch("ex_" + name, steps, ansi=ansi, status=status)
                    actual, _ = self.launch(name, steps, ansi=ansi, status=status)
                    # Each read can also include some of the trailing newline.
                    end = steps[-1][0]
                    self.assertEqual(expected.partition(end)[0], actual.partition(end)[0])

    @unittest.skipIf(os.name == "nt", "POSIX time zone rules")
    def test_local_dates(self):
        from unittest.mock import patch

        # Use dates on opposite sides of the daylight saving transition.
        with patch.dict(os.environ, TZ="EST5EDT,M3.2.0,M11.1.0"):
            (self.root / "ski-rust.tsv").write_bytes(
                b"SKI2\n42\tWinter\t1704067200\n30\tSummer\t1719792000\n")
            steps = [(b"[E] to Exit:", b"H"), (b"to continue:", b"\rE"), (b"Goodbye", b"")]
            text, _ = self.launch("ski", steps, status=10)
            self.assertIn(b"December 31, 2023 at 07:00PM\n\r", text)
            self.assertIn(b"June 30, 2024 at 08:00PM\n\r", text)
            if NATIVE and Path(NATIVE).with_name("ex_ski").exists():
                # The supported Unix targets have a 64-bit time_t.
                record = struct.Struct("@36sIq")
                (self.root / "skigame.dat").write_bytes(
                    record.pack(b"Winter", 42, 1704067200) +
                    record.pack(b"Summer", 30, 1719792000) + bytes(13 * record.size))
                native, _ = self.launch("ex_ski", steps, status=10)
                self.assertEqual(text.partition(b"Goodbye")[0], native.partition(b"Goodbye")[0])
            self.add()
            path = self.root / "vote.qst"
            row = bytearray(path.read_bytes())
            struct.pack_into("<I", row, 660, 1719792000)
            path.write_bytes(row)
            text, _ = self.cast(2)
            stamp = b"Question created by Ada on Sun Jun 30 20:00:00 2024\n\r"
            self.assertIn(stamp, text)
            if NATIVE:
                native, _ = self.launch("C", [(b"option of your choice", b"R1"),
                                              (b"TOTAL: 1", b"\rQE")], user="Voter 2", node=3)
                self.assertIn(stamp, native)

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
        menu = b"[H] to view High Scores, [E] to Exit"
        for ansi, encoding in [(False, "IBM437"), (True, "IBM437"), (True, "UTF-8")]:
            codec = "cp437" if encoding == "IBM437" else "utf8"
            marker = "■".encode(codec) if ansi else b"o"
            text, _ = self.launch("ski", [
                (menu, b"\r"), (marker, b"w"), (marker, b"q" * 20),
                (b"Game Over", b""), (b"return to menu", b"\r"),
                (menu, b"E"), (b"Goodbye from SKIGAME!", b"")], ansi=ansi, encoding=encoding, status=10)
            self.assertIn(b"Prepare yourself for the challenge of Grand Slalom", text)
            self.assertIn(b"Your Score is: ", text)
            self.assertIn(b"Congratulations!", text)
            self.assertEqual(b"\x1b[" in text, ansi)
            if ansi:
                self.assertIn("▓".encode(codec), text)
                self.assertIn(b"\x1b[16D", text)
            else:
                self.assertIn(b"\\" + b" " * 15 + b"o" + b" " * 14 + b"\\", text)
        text, _ = self.launch("ski", [(menu, b"H"), (b"Record Date", b""),
                                      (b"to continue", b"\rE"), (b"Goodbye", b"")], status=10)
        self.assertIn(b"Ada", text)
        self.assertIn(b" at ", text)
        self.assertFalse((self.root / "skigame.dat").exists())
        scores = (self.root / "ski-rust.tsv").read_bytes()
        self.assertRegex(scores, rb"^SKI2\n(?:\d+\tAda\t\d+\n){3}$")

    def add(self):
        self.launch("vote", [(b"option of your choice", b"AFruit?\rApple\rPear\r\rNY"),
                             (b"option of your choice", b"E"), (b"Returning to BBS", b"")])
        self.assertEqual((self.root / "vote.qst").stat().st_size, 664)
        self.assertTrue((self.root / "VOTE.SYN").exists())

    def cast(self, node):
        return self.launch("vote", [(b"option of your choice", b"V1"), (b"Enter answer number", b"2\r"),
                                    (b"TOTAL:", b"\r"), (b"voted on all", b"\rE")],
                           node=node, user=f"Voter {node}")

    def test_vote(self):
        self.add()
        with ThreadPoolExecutor(2) as workers:
            list(workers.map(self.cast, (2, 3)))
        text, _ = self.launch("vote", [(b"option of your choice", b"V"), (b"voted on all", b"\rR1"),
                                      (b"TOTAL: 2", b"\rQE")], node=4, user="Voter 2")
        self.assertIn(b"Question created by Ada on ", text)
        self.assertIn(b"100%     " + b"=" * 31, text)
        users = (self.root / "vote.usr").read_bytes()
        self.assertEqual(len(users), 3 * 236)
        self.assertEqual([users[i+36] for i in range(0, len(users), 236)], [0, 1, 1])
        data = (self.root / "vote.qst").read_bytes()
        self.assertEqual(struct.unpack_from("<I", data, 560), (2,))
        self.assertEqual(struct.unpack_from("<I", data, 616), (2,))
        log = (self.root / "vote.log").read_bytes()
        self.assertIn(b"User adding questions: Fruit?", log)
        self.assertIn(b"User has voted on 1 question(s)", log)

    def test_vote_menu(self):
        self.launch("vote", [
            (b"option of your choice", b"H"), (b"wish to hangup?", b"N"),
            (b"option of your choice", b"AColor?\rRed\r\rYYR"),
            (b"no questions that you have voted on", b"\rV1"),
            (b"Enter answer number", b"8\r"), (b"not a valid response", b"\r"),
            (b"add your own response", b"A\rBlue\r"), (b"100%", b"\r\rE")], ansi=True)
        (self.root / "door.cfg").write_text("ViewUnanswered Yes\n", encoding="ascii")
        self.launch("vote", [(b"option of your choice", b"R1"), (b"Blue", b""),
                             (b"TOTAL: 1", b"\rQH"), (b"wish to hangup?", b"Y")], user="Bob")

    def test_vote_pages(self):
        self.add()
        path = self.root / "vote.qst"
        row = path.read_bytes()
        path.write_bytes(b"".join(f"Poll{i:02}".encode() + row[6:] for i in range(1, 20)))
        self.launch("vote", [(b"option of your choice", b"V"), (b"H. Poll17", b"N"),
                             (b"[Page 2]", b"P"), (b"[Page 1]", b"N1"),
                             (b"Enter answer number", b"1\r"), (b"TOTAL: 1", b"\r"),
                             (b"1. Poll19", b""), (b"[Page 2]", b"QR"),
                             (b"[Page 1]", b"1"), (b"Poll18", b""), (b"TOTAL: 1", b"\rQE")])
        self.assertEqual((self.root / "vote.usr").read_bytes()[36+17], 1)

    def test_vote_errors(self):
        for path in ("vote.usr", "vote.qst"):
            record = self.root / path
            record.write_bytes(b"truncated")
            _, err = self.launch("vote", [(b"record format", b"\r")], fail=True)
            self.assertIn(b"record", err)
            self.assertEqual(record.read_bytes(), b"truncated")
            record.unlink()
        self.add()
        # A colliding temporary directory forces a failed replacement on every OS.
        (self.root / "vote.qst.new").mkdir()
        old = (self.root / "vote.qst").read_bytes()
        self.launch("vote", [(b"option of your choice", b"V11\r"),
                             (b"Unable to write", b"\rE")])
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
        self.launch("vote", [(b"option of your choice", b"V"), (b"voted on all", b"\rR1"),
                             (b"TOTAL: 1", b"\rQE")], user="Bert", node=3)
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
