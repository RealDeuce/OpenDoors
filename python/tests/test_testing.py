"""Use the installed testing API from outside the game process."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import sys
import tempfile
import textwrap
import unittest

from opendoors.testing import CallerError, CallerTimeout, run_door


def program(source):
    return [sys.executable, "-I", "-c", textwrap.dedent(source)]


class Callers(unittest.TestCase):
    def test_script(self):
        with tempfile.TemporaryDirectory() as directory:
            child = program("""
                from opendoors import Door
                import os, sys
                assert os.environ["SCORES"] == "test"
                print("!" * 200000, file=sys.stderr)
                with Door() as d:
                    assert d.system.node == 3 and d.user.security == 17
                    assert d.terminal.ansi and d.terminal.columns == 96
                    d.print(d.user.name + "?")
                    d.print(d.read_key().char + "?")
                    d.print(d.read_key().char + "!")
                print("finished")
            """)
            result = run_door(child, [("Renée?".encode(), b"y"), (b"y?", b"n")],
                              cwd=directory, node=3, user="Renée", user_id="account",
                              security=17, ansi=True, columns=96, encoding="UTF-8",
                              env={"SCORES": "test"})
            self.assertEqual(result.returncode, 0, result.stderr[-300:])
            self.assertIn("Renée?y?n!".encode(), result.transcript)
            self.assertIn(b"finished", result.stdout)
            self.assertTrue(result.stderr.startswith(b"!" * 200000))
            self.assertFalse(list(Path(directory).glob("*.drp")))

    def test_disconnect(self):
        result = run_door(program("""
            from opendoors import Door, SessionEnded
            with Door() as d:
                d.print("play?")
                try:
                    d.read_key()
                except SessionEnded:
                    print("save rating")
        """), [(b"play?", None)])
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(b"save rating", result.stdout)

    def test_timeout_and_missing_prompt(self):
        with self.assertRaises(CallerTimeout) as failure:
            run_door(program("import time; time.sleep(30)"), [(b"go", b"x")], timeout=0.5)
        self.assertIsNotNone(failure.exception.result.returncode)
        self.assertEqual(failure.exception.prompt, b"go")
        with self.assertRaises(CallerError) as failure:
            run_door(program("print('bad setup'); raise SystemExit(7)"), [(b"go", b"x")])
        self.assertEqual(failure.exception.result.returncode, 7)
        self.assertIn(b"bad setup", failure.exception.result.stdout)

    def test_final_output_and_exit_timeout(self):
        result = run_door(program("""
            from opendoors import Door
            with Door() as d:
                d.print("ok" * 65536)
        """))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.transcript, b"ok" * 65536)
        with self.assertRaises(CallerTimeout) as failure:
            run_door(program("import time; time.sleep(30)"), timeout=0.5)
        self.assertIsNone(failure.exception.prompt)

    def test_parallel(self):
        child = program("""
            from opendoors import Door
            with Door() as d:
                d.print(d.user.name + "?")
                d.read_key()
        """)
        def call(node):
            user = f"Caller{node}"
            return run_door(child, [(user.encode() + b"?", b"x")], user=user, node=node)
        with ThreadPoolExecutor(2) as pool:
            for result in pool.map(call, (1, 2)):
                self.assertEqual(result.returncode, 0, result.stderr)

    def test_validation(self):
        for invalid in (dict(user="x\ny"), dict(node=0), dict(columns=65536),
                        dict(encoding="unknown"), dict(timeout=0), dict(user_id="")):
            with self.assertRaises(ValueError):
                run_door(["never-start"], **invalid)
        with self.assertRaises(ValueError):
            run_door(["never-start"], [(b"bye", None), (b"more", b"")])
