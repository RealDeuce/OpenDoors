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
    def test_doordrop_line_width(self):
        with self.assertRaises(ValueError):
            run_door(program("pass"), drop_format="doordrop", user="x" * 242)
        with self.assertRaises(ValueError):
            run_door(program("pass"), drop_format="doordrop", security=None)

        with self.assertRaises(ValueError):
            run_door(program("pass"), drop_format="doordrop", user_number=2147483648)

    def test_half_close_and_doordrop(self):
        from opendoors.testing import Reply
        child = program(r"""
            from opendoors import Door, ExitReason, SessionEnded
            with Door.from_args(silent=True) as d:
                d.print("ready")
                assert d.read_char() == "x" and d.read_char() == "q"
                # Once the queue drains, another terminal write can service EOF.
                try:
                    d.read_char()
                except SessionEnded:
                    assert d.exit_info.reason == ExitReason.CARRIER_LOST
                    print("saved")
        """)
        for fmt in ("bbsdev", "doordrop"):
            result = run_door(child, [(b"ready", Reply(b"xq", half_close=True))], drop_format=fmt)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn(b"saved", result.stdout, result.stderr)
        with self.assertRaises(ValueError):
            run_door(child, [(b"", Reply(b"", half_close=True)), (b"", b"")])

    def test_continuations(self):
        child = program("""
            from opendoors import Door
            with Door.from_args(silent=True) as door:
                assert door.launch_info.source_number == '42'
        """)
        r = run_door(child + ["--drop", "{drop}"], drop_format="gap", user_id="42",
                     continuations=["1,2", "3,\x1a4"])
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(r.returned_drop.splitlines()[23:25], [b"1,2", b"3,\x1a4"])

    def test_environment_stdio_validation(self):
        child = program("""
            import sys
            from opendoors import Door, Unsupported
            expected = Unsupported if sys.platform == "win32" else ValueError
            try:
                with Door.from_args(silent=True, local_stdio=True):
                    raise AssertionError("admitted socket")
            except expected:
                print("rejected")
        """)
        result = run_door(child)
        self.assertIn(b"rejected", result.stdout, result.stderr)

    def test_plain_clear_after_color(self):
        child = program(r"""
            from opendoors import Door
            with Door.from_args(silent=True) as door:
                door.write_emulated(b"\x1b[0;37;40mText")
                door.clear_screen()
        """)
        for fmt in ("bbsdev", "door32"):
            args = ["--drop", "{drop}"] if fmt == "door32" else []
            result = run_door(child + args, drop_format=fmt)
            self.assertTrue(result.transcript.endswith(b"\x1b[0;37;40mText\x0c"))
            self.assertEqual(result.returncode, 0, result.stderr)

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
            self.assertIn("Renée?y?n!", result.text())
            self.assertIn(b"finished", result.stdout)
            self.assertTrue(result.stderr.startswith(b"!" * 200000))
            self.assertFalse(list(Path(directory).glob("*.drp")))

    def test_stale_return_after_disconnect(self):
        child = program("""
            import sys
            from pathlib import Path
            from opendoors import Door, ExitReason, SessionEnded, WritebackIssue, writeback_info
            try:
                with Door.from_args(silent=True) as d:
                    assert d.writeback_info is None
                    Path(sys.argv[2]).write_bytes(b"replacement")
                    d.print("Ready")
                    d.read_char()
            except SessionEnded:
                assert d.exit_info.reason == ExitReason.CARRIER_LOST
                assert d.writeback_info.code != 0
                info = d.writeback_info
                assert info == writeback_info() and info.code != 0
                assert info.issue is WritebackIssue.STALE and info.path == Path(sys.argv[2])
                assert info.system_error is None
            else:
                raise AssertionError("expected disconnect")
        """)
        result = run_door(child + ["--drop", "{drop}", "--socket", "{handle}"],
                          [(b"Ready", None)], drop_format="wildcat")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.returned_drop, b"replacement")

    def test_door_sys(self):
        child = program("""
            from opendoors import Door
            with Door.from_args(silent=True) as d:
                assert d.user.number == 17
                assert d.launch_info.source_number == "0"*252+"17"
                assert not d.launch_info.has_source_key
                d.print("Ready")
        """)
        for fmt, count in (("gap",31),("wildcat",52)):
            result = run_door(child + ["--drop","{drop}","--socket","{handle}"],
                              drop_format=fmt, user_id="17".zfill(254))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn(b"Ready",result.transcript)
            self.assertEqual(len(result.returned_drop.splitlines()),count)
            self.assertEqual(result.returned_drop.splitlines()[25], b"17".zfill(254))

    def test_door32_accounts(self):
        child = program("""
            import sys
            from pathlib import Path
            line = Path(sys.argv[1]).read_bytes().splitlines()[4]
            assert line == sys.argv[2].encode("ascii"), line
        """)
        for account, expected in [(None, "7"), ("", ""), ("0", "0"), ("00017", "00017")]:
            run = run_door([*child, "{drop}", expected], node=7,
                           drop_format="door32", user_id=account)
            self.assertEqual(run.returncode, 0, run.stderr)
        for invalid in (" ", "7\n", "-1", "2147483648"):
            with self.assertRaises(ValueError):
                run_door(child, drop_format="door32", user_id=invalid)

    def test_door32(self):
        child = program("""
            import os, sys
            from pathlib import Path
            from opendoors import Door, Color
            assert "BBSDEV_DRP" not in os.environ
            path = Path(sys.argv[1])
            lines = path.read_bytes().decode("cp437").splitlines()
            assert lines[0] == "2" and lines[4:7] == ["34", "Renée", "Renée"]
            if len(sys.argv) > 2:
                assert sys.argv[2] == lines[1]
            with Door(drop=path) as door:
                assert door.user.security == 55 and door.system.node == 2
                door.print("Renée?", fg=Color.YELLOW)
                door.print(door.read_key().char)
        """)
        with tempfile.TemporaryDirectory() as directory:
            for suffix in ([], ["{handle}"]):
                result = run_door([*child, "{drop}", *suffix], [(b"Ren\x82e?", b"x")],
                                  drop_format="door32", cwd=directory, user="Renée", user_id="34",
                                  node=2, security=55, ansi=True, env={"BBSDEV_DRP": "wrong"})
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertTrue(result.transcript.startswith(b"\xff\xfd\x05"), result.transcript)
                self.assertIn("\033[", result.text())
                self.assertIn("Renée?x", result.text(strip_ansi=True))
                self.assertFalse(list(Path(directory).glob("DOOR32.SYS")))

    def test_synchronized_paced_replies(self):
        from threading import Event
        from opendoors.testing import Reply
        ready, resume = Event(), Event()
        child = program("""
            from opendoors import Door
            from time import monotonic
            with Door() as d:
                d.print("go?")
                start = monotonic()
                assert d.read_char() == "a"
                assert d.read_char() == "b"
                assert monotonic() - start >= .08
                d.print("done")
        """)
        with ThreadPoolExecutor() as pool:
            reply = Reply(b"ab", signal=ready, wait_for=resume, delay=.05, interval=.05)
            first = pool.submit(run_door, child, [(b"go?", reply)], node=1)
            try:
                self.assertTrue(ready.wait(5))
                second = run_door(child, [(b"go?", Reply(b"ab", interval=.1))], node=2)
                self.assertIn(b"done", second.transcript, second.stderr)
                self.assertFalse(first.done())
            finally:
                resume.set()
            self.assertIn(b"done", first.result().transcript)
        with self.assertRaises(CallerTimeout):
            run_door(child, [(b"go?", Reply(b"a", wait_for=Event()))], timeout=.5)
        for opts in (dict(interval=-1), dict(delay=float("nan"))):
            with self.assertRaises(ValueError):
                Reply(b"x", **opts)

    def test_styled_retry(self):
        child = program("""
            from opendoors import Door, Color
            with Door() as d:
                d.set_color(Color.GREY, Color.BLACK)
                before = d.attribute
                d.print("price?")
                assert d.read_int(5, 20, invalid="retry%", invalid_fg=Color.YELLOW) == 11
                assert d.attribute == before
                d.print("saved")
        """)
        result = run_door(child, [(b"price?", b"0200\r11\r")], ansi=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.text(strip_ansi=True), "price?retry%saved")
        self.assertRegex(result.transcript, rb"price\?\x1b\[[0-9;]+mretry%\x1b\[[0-9;]+msaved")

    def test_extension_lines(self):
        child = program("""
            from pathlib import Path
            import sys
            assert Path(sys.argv[1]).read_bytes().decode("cp437").splitlines()[11:] == ["", "Café"]
        """)
        result = run_door([*child, "{drop}"], drop_format="door32", extensions=["", "Café"])
        self.assertEqual(result.returncode, 0, result.stderr)
        for bad in ("a", ["a\nb"], ["\x00"], ["🍂"]):
            with self.assertRaises(ValueError):
                run_door(child, drop_format="door32", extensions=bad)
        with self.assertRaises(ValueError):
            run_door(child, extensions=["extra"])

    def test_default_directory(self):
        result = run_door(program("""
            from opendoors import Door
            with Door() as door:
                door.print("OK")
        """), drop_format="door32")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue(result.transcript.startswith(b"\xff\xfd\x05OK"), result.transcript)

    def test_wire_text(self):
        from opendoors.testing import DoorRun
        wire = b"\xff\xfb\x01Hi\xff\xfa\x05\xff\xff\xff\xf0\xff\xff\x1b[0m!\xff"
        self.assertEqual(DoorRun(0, wire, b"", b"", telnet=True).text(strip_ansi=True), "Hi\xa0!")
        self.assertEqual(DoorRun(0, b"\xff", b"", b"").text(), "\xa0")
        self.assertEqual(DoorRun(0, b"ok\xff", b"", b"", encoding="UTF-8").text(), "ok\ufffd")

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
                        dict(encoding="unknown"), dict(timeout=0), dict(user_id=""),
                        dict(drop_format="invalid"), dict(drop_format="door32", user_id="A"),
                        dict(drop_format="door32", rows=99), dict(drop_format="door32", encoding="UTF-8")):
            with self.assertRaises(ValueError):
                run_door(["never-start"], **invalid)
        with self.assertRaises(ValueError):
            run_door(["never-start"], [(b"bye", None), (b"more", b"")])
