"""Exercise Go doors with the same scripted BBS clients as C and Rust."""

import importlib.util
import os
import select
import time
import threading
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("fixtures", ROOT / "rust/tools/test_examples.py")
fixtures = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fixtures)
fixtures.EXTENDED = True
fixtures.NATIVE = Path(os.environ["GO_C_VOTE"]).resolve() if os.getenv("GO_C_VOTE") else None
RUST = os.getenv("GO_RUST_EXAMPLES")
MENU = b"[E] to Exit:"
VOTE = b"option of your choice"


class Examples(unittest.TestCase):
    setUp = fixtures.Examples.setUp
    launch = fixtures.Examples.launch
    test_hello = fixtures.Examples.test_hello
    test_ski = fixtures.Examples.test_ski
    add = fixtures.Examples.add
    cast = fixtures.Examples.cast
    test_vote = fixtures.Examples.test_vote
    test_vote_menu = fixtures.Examples.test_vote_menu
    test_vote_pages = fixtures.Examples.test_vote_pages
    test_vote_errors = fixtures.Examples.test_vote_errors
    test_extended_contention = fixtures.Examples.test_extended_contention
    test_c_screens = fixtures.Examples.test_c_screens
    test_c_vote = fixtures.Examples.test_c_vote

    def test_sustained_input(self):
        # Balanced turns keep the skier on the course for multiple frames.
        wire, _ = self.launch("ski", [(MENU, b"\r"), (b"o", b"qw" * 100),
                                      (b"o", b"qw" * 100), (b"o", b"q" * 30),
                                      (b"return to menu", b"\rE"), (b"Goodbye", b"")], status=10)
        self.assertRegex(wire, rb"Your Score is: (?:[2-9]|\d\d+)")

    def test_open_question(self):
        self.launch("vote", [(VOTE, b"AFruit?\rApple\r\rYY"),
                             (VOTE, b"V1A\rPear\r"), (b"Pear", b""),
                             (b"TOTAL: 1", b"\r\rE")])
        text, _ = self.launch("vote", [(VOTE, b"R1"), (b"TOTAL: 1", b"\rQE")], node=2)
        self.assertRegex(text, rb"Pear +1 +100%")

    def test_menu_display(self):
        wire, _ = self.launch("vote", [(VOTE, b"E"), (b"Returning to BBS", b"")], ansi=True)
        self.assertEqual(wire.split(VOTE)[0].count(b"\x1b[2J"), 1)
        self.assertIn(b"(32767 mins)", wire)
        (self.root / "VOTE.ans").write_bytes(b"Custom choices")
        self.launch("vote", [(b"Custom choices", b"H"), (b"wish to hangup?", b"N"),
                             (b"Custom choices", b"E"), (b"Returning to BBS", b"")], ansi=True)

    def test_unanswered_results(self):
        self.add()
        (self.root / "door.cfg").write_text("viewunanswered YES\n", encoding="ascii")
        self.launch("vote", [(VOTE, b"R1"), (b"Nobody has voted", b"\rQE")])
        (self.root / "door.cfg").write_text("ViewUnanswered Yes\nViewUnanswered No\n",
                                            encoding="ascii")
        self.launch("vote", [(VOTE, b"R"), (b"no questions that you have voted on", b"\rE")])

    def test_cancellations(self):
        self.launch("vote", [(VOTE, b"V"), (b"No questions", b"\rA\r"),
                             (VOTE, b"AQuestion\r\r"), (VOTE, b"AQuestion\rOne\r\rNN"),
                             (VOTE, b"E")])
        self.assertFalse((self.root / "vote.qst").exists())
        self.add()
        self.launch("vote", [(VOTE, b"V1Q\r"), (VOTE, b"E")])
        self.assertEqual((self.root / "vote.usr").read_bytes()[36], 0)

    def test_unicode_score(self):
        # A different node may have stored a name outside the CP437 display set.
        path = self.root / "ski-rust.tsv"
        data = "SKI2\n23\tRenée李\t1234\n".encode()
        path.write_bytes(data)
        self.launch("ski", [(MENU, b"H"), (b"Ren\x82e?", b"\rE"),
                            (b"Goodbye", b"")], status=10)
        self.assertEqual(path.read_bytes(), data)

    def test_same_caller(self):
        self.add()

        def delayed_vote():
            yield VOTE, b"V1"
            yield b"Enter answer number", b""
            # Another session for Ada finishes while her first prompt is open.
            self.launch("vote", [(VOTE, b"V11\r"), (b"TOTAL: 1", b"\r\rE")], node=2)
            yield b"to quit", b"2\r"
            yield b"Already voted", b"\rR1"
            yield b"TOTAL: 1", b"\rQE"

        self.launch("vote", delayed_vote())

    def test_incompatible_scores(self):
        path = self.root / "ski-rust.tsv"
        for data in (b"SKI1\n7\tAda\n", b"SKI2\n7\tAda\t123"):
            path.write_bytes(data)
            self.launch("ski", [(MENU, b"H"), (b"Unable to access high score file!", b"\rE"),
                                (b"Goodbye", b"")], status=10)
            self.assertEqual(path.read_bytes(), data)

    def test_collision(self):
        # Queue turns at launch so waiting for the prompt cannot cost a frame.
        self.launch("ski", [(b"", b"\r" + b"q" * 20), (b"veered off the course", b""),
                            (b"Your Score is: 0", b"\rE"), (b"Goodbye", b"")], status=10)

    def test_utf8_course(self):
        course = ("▀" + "█" * 15 + "■" + "█" * 14 + "▀").encode()
        self.launch("ski", [(MENU, b"\r"), (course, b""),
                            (b"\x1b[16D", b""), ("▓".encode(), b"Q" * 20),
                            (b"return to menu", b"\rE"), (b"Goodbye", b"")],
                    ansi=True, encoding="UTF-8", status=10)

    @unittest.skipUnless(RUST and fixtures.NATIVE, "set GO_RUST_EXAMPLES and GO_C_VOTE")
    def test_mixed_nodes(self):
        self.add()
        self.launch("C", [(b"option of your choice", b"V1"), (b"Enter answer number", b"1\r"),
                          (b"TOTAL: 1", b"\r\rE")], user="Bert", node=2)
        with fixtures.ThreadPoolExecutor(2) as workers:
            go = workers.submit(self.cast, 3)
            self.launch("rust-vote", [(VOTE, b"V1"), (b"Enter answer number", b"2\r"),
                                      (b"TOTAL:", b"\r\rE")],
                        user="Carol", node=4)
            go.result()
        self.launch("vote", [(VOTE, b"V"), (b"voted on all", b"\rR1"),
                             (b"TOTAL: 3", b"\rQE")], user="Carol", node=5)
        self.launch("C", [(b"option of your choice", b"R1"), (b"TOTAL: 3", b"\rQE")],
                    user="Voter 3", node=6)
        self.assertEqual((self.root / "vote.usr").stat().st_size, 4 * 236)

    @unittest.skipUnless(RUST, "set GO_RUST_EXAMPLES")
    def test_shared_scores(self):
        race = [(MENU, b"\r"), (b"o", b""), (b"o", b"q" * 20),
                (b"return to menu", b"\rE"), (b"Goodbye", b"")]
        self.launch("ski", race, status=10)
        self.launch("rust-ski", [(MENU, b"H"), (b"Ada", b"\r"), *race],
                    user="Grace", node=2, status=10)
        self.launch("ski", [(MENU, b"H"), (b"Grace", b"\rE"), (b"Goodbye", b"")], status=10)

    @unittest.skipUnless(RUST, "set GO_RUST_EXAMPLES")
    def test_concurrent_scores(self):
        # Both nodes view the table before racing. Each must reload it
        # under SkiScores when saving to preserve both updates.
        ready = threading.Barrier(2, timeout=5)

        def finish():
            yield MENU, b"H"
            yield b"to continue", b"\r"
            ready.wait()
            yield MENU, b"\r"
            yield b"o", b""
            yield b"o", b"q" * 20
            yield b"return to menu", b"\rE"
            yield b"Goodbye", b""

        self.command("ski")
        with fixtures.ThreadPoolExecutor(2) as workers:
            go = workers.submit(self.launch, "ski", finish(), user="Grace", status=10)
            self.launch("rust-ski", finish(), user="Ada", node=2, status=10)
            go.result()
        scores = (self.root / "ski-rust.tsv").read_text().splitlines()
        self.assertEqual(scores[0], "SKI2")
        self.assertCountEqual([line.split("\t")[1] for line in scores[1:]], ["Grace", "Ada"])

    test_binary = fixtures.Examples.test_binary

    @unittest.skipIf(os.name == "nt", "POSIX stdio transport")
    def test_piped_prompt(self):
        env = fixtures.clean_env()
        env.pop("OPENDOORS_LOCAL_DISPLAY", None)
        with subprocess.Popen([*self.command("hello"), "--local", "--silent"],
                              stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, env=env, cwd=self.root) as child:
            try:
                limit = time.monotonic() + 3
                data = b""
                while b"Press any key" not in data:
                    self.assertTrue(select.select([child.stdout], [], [], max(0, limit - time.monotonic()))[0],
                                    "prompt was buffered while waiting for input")
                    part = os.read(child.stdout.fileno(), 1024)
                    self.assertTrue(part)
                    data += part
                child.communicate(input=b"x", timeout=5)
                self.assertEqual(child.returncode, 0)
            finally:
                if child.poll() is None:
                    child.kill()
                    child.communicate()

    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.bin = Path(tmp.name).resolve()

    def command(self, program):
        if program == "C" or program.startswith("ex_"):
            return fixtures.Examples.command(self, program)
        if program.startswith("rust-"):
            return [Path(RUST) / (program[5:] + fixtures.SUFFIX)]
        exe = self.bin / (program + fixtures.SUFFIX)
        if not exe.exists():
            subprocess.run(["go", "build", "-tags", os.getenv("GO_EXAMPLE_TAGS", ""),
                            "-o", exe, "./go/examples/" + program], cwd=ROOT,
                           env=dict(os.environ, GOPROXY="off", GOTOOLCHAIN="local",
                                    GOWORK="off"), check=True, timeout=180)
        return [exe]


if __name__ == "__main__":
    unittest.main()
