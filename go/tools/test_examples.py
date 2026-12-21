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
fixtures.NATIVE = os.getenv("GO_C_VOTE")
RUST = os.getenv("GO_RUST_EXAMPLES")


class Examples(unittest.TestCase):
    setUp = fixtures.Examples.setUp
    launch = fixtures.Examples.launch
    test_hello = fixtures.Examples.test_hello
    test_ski = fixtures.Examples.test_ski
    add = fixtures.Examples.add
    cast = fixtures.Examples.cast
    test_vote = fixtures.Examples.test_vote
    test_vote_errors = fixtures.Examples.test_vote_errors
    test_extended_contention = fixtures.Examples.test_extended_contention
    test_c_vote = fixtures.Examples.test_c_vote

    def test_sustained_input(self):
        # Keep the queue populated with balanced turns as frames advance.
        self.launch("ski", [(b"Steer", b"ad" * 100), (b"Score 1", b"ad" * 100),
                            (b"Score 2", b"q"), (b"Final score", b"")])

    def test_open_question(self):
        self.launch("vote", [(b"[E]xit", b"AFruit?\rApple\r\rYY"),
                             (b"Question saved", b"V1\rA\rPear\r"),
                             (b"Vote recorded", b""), (b"Pear   1", b"E")])
        self.launch("vote", [(b"[E]xit", b"R1\r"), (b"Pear   1", b"E")], node=2)

    def test_collision(self):
        # Queue turns at launch so waiting for the prompt cannot cost a frame.
        self.launch("ski", [(b"", b"a" * 20), (b"Steer", b""),
                            (b"Off the course", b""), (b"Final score 0", b"")])

    @unittest.skipUnless(RUST and fixtures.NATIVE, "set GO_RUST_EXAMPLES and GO_C_VOTE")
    def test_mixed_nodes(self):
        self.add()
        self.launch("C", [(b"option of your choice", b"V1"), (b"Enter answer number", b"1\r"),
                          (b"TOTAL: 1", b"\r\rE")], user="Bert", node=2)
        with fixtures.ThreadPoolExecutor(2) as workers:
            go = workers.submit(self.cast, 3)
            self.launch("rust-vote", [(b"[E]xit", b"V1\r2\r"), (b"Vote recorded", b"E")],
                        user="Carol", node=4)
            go.result()
        self.launch("vote", [(b"[E]xit", b"V1\r"), (b"Already voted", b"R1\r"),
                             (b"Total 3", b"E")], user="Carol", node=5)
        self.launch("C", [(b"option of your choice", b"R1"), (b"TOTAL: 3", b"\rQE")],
                    user="Voter 3", node=6)
        self.assertEqual((self.root / "vote.usr").stat().st_size, 4 * 236)

    @unittest.skipUnless(RUST, "set GO_RUST_EXAMPLES")
    def test_shared_scores(self):
        self.launch("ski", [(b"Score 1", b"q"), (b"Final score", b"")])
        self.launch("rust-ski", [(b"Ada", b""), (b"Score 1", b"q"), (b"Final score", b"")],
                    user="Grace", node=2)
        self.launch("ski", [(b"Grace", b""), (b"Steer", b"q"), (b"Final score", b"")])

    @unittest.skipUnless(RUST, "set GO_RUST_EXAMPLES")
    def test_concurrent_scores(self):
        # Let both games load the original scores before either finishes.
        # Each must reload while holding SkiScores to preserve both updates.
        ready = threading.Barrier(2, timeout=5)

        def finish():
            yield b"Score 1", b""
            ready.wait()
            yield b"Player", b"q"
            yield b"Final score", b""

        self.command("ski")
        with fixtures.ThreadPoolExecutor(2) as workers:
            go = workers.submit(self.launch, "ski", finish(), user="Grace")
            self.launch("rust-ski", finish(), user="Ada", node=2)
            go.result()
        scores = (self.root / "ski-rust.tsv").read_text().splitlines()
        self.assertEqual(scores[0], "SKI1")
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
        if program == "C":
            return [fixtures.NATIVE]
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
