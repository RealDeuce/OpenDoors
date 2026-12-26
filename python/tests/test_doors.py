"""Use the same socket, transcript and storage checks as Rust."""
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import runpy
import sqlite3
import struct
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
EXAMPLES = ROOT / "python/examples"
sys.path.insert(0, str(ROOT / "rust/tools"))
import test_examples as fixtures
sys.path.pop(0)

fixtures.EXTENDED = True
native_vote = os.environ.get("PYTHON_DOOR_C_VOTE")
fixtures.NATIVE = Path(native_vote).resolve() if native_vote else None

MENU = b"option of your choice"


class Doors(fixtures.Examples):
    def command(self, program):
        if program == "C":
            return super().command(program)
        if program.startswith("ex_"):
            return [fixtures.NATIVE.with_name(program)]
        if program == "rust":
            return [os.environ["PYTHON_DOOR_RUST_VOTE"]]
        return [sys.executable, "-I", EXAMPLES / (program + ".py")]

    def test_c_screens(self):
        if not fixtures.NATIVE or not fixtures.NATIVE.with_name("ex_ski").exists():
            self.skipTest("build ex_hello, ex_ski and ex_vote and set PYTHON_DOOR_C_VOTE")
        self.add()
        poll = self.root / "vote.qst"
        users = self.root / "vote.usr"
        question = poll.read_bytes()
        for ansi in (False, True):
            first = (b"\xdf" + b"\xdb"*15 + b"\xfe" + b"\xdb"*14 + b"\xdf" if ansi else
                     b"\\" + b" "*15 + b"o" + b" "*14 + b"\\")
            for name, steps, end in [
                ("hello", [(b"BBS!", b"x")], b"BBS!"),
                ("ski", [(b"[E] to Exit:", b"\r"), (first, b"q"*35),
                         (b"to return to menu:", b"\re"), (b"Goodbye from SKIGAME!", b"")], first),
                ("vote", [(MENU, b"V12\r"), (b"TOTAL: 1", b"\r\rE"),
                          (b"Returning to BBS", b"")], b"Returning to BBS"),
            ]:
                with self.subTest(name=name, ansi=ansi):
                    screens = []
                    for program in ("ex_" + name, name):
                        if name == "vote":
                            # Replay the same poll, creation time and voter flags.
                            users.write_bytes(b"")
                            poll.write_bytes(question)
                        wire, _ = self.launch(program, steps, ansi=ansi, fail=name == "ski")
                        screens.append(wire.partition(end)[0])
                    self.assertEqual(*screens)

    def test_hello(self):
        message = (b"Hello world! This is a very simple OpenDoors program.\n\r"
                   b"Press any key to return to the BBS!")
        text, _ = self.launch("hello", [(b"Press any key", b"x"), (b"BBS!", b"")])
        self.assertTrue(text.startswith(message))
        if os.name != "nt":
            env = fixtures.clean_env()
            env.pop("OPENDOORS_LOCAL_DISPLAY", None)
            local = subprocess.run([*self.command("hello"), "--local", "--silent"],
                                   input=b"x", env=env, cwd=self.root,
                                   capture_output=True, timeout=5, check=True)
            self.assertIn(b"Press any key to return to the BBS!", local.stdout)

    def test_ski(self):
        menu = b"[E] to Exit:"
        for ansi, encoding in [(False, "IBM437"), (True, "IBM437"), (True, "UTF-8")]:
            codec = "cp437" if encoding == "IBM437" else "utf8"
            course = ("▀" + "█"*15 + "■" + "█"*14 + "▀").encode(codec)
            first = course if ansi else b"\\" + b" "*15 + b"o" + b" "*14 + b"\\"
            # Survive one frame before steering into the bank.
            second = "▓".encode(codec) if ansi else b"\r\n"
            wire, _ = self.launch("ski", [
                (menu, b"\r"), (first, b""), (second, b"Q"*35),
                (b"to return to menu:", b"\r"), (menu, b"h"),
                (b"to continue:", b"\r"), (menu, b"e"), (b"Goodbye from SKIGAME!", b""),
            ], ansi=ansi, encoding=encoding, fail=True)
            self.assertIn(b"Grand Slalom downhill skiing!", wire)
            self.assertIn(b"key to ski left", wire)
            self.assertIn(b"key to ski right", wire)
            self.assertIn(b"!!! Game Over !!!", wire)
            self.assertRegex(wire, rb"Your Score is: [1-9]\d*")
            self.assertIn(b"Congratulations!", wire)
            self.assertIn(b"Player                            Score     Record Date", wire)
            self.assertRegex(wire, rb"Ada +\d+ +[^\r\n]+ at \d\d:\d\d[AP]M")
            self.assertEqual(b"\x1b[" in wire, ansi)
            if ansi:
                self.assertIn(b"\x1b[16D", wire)
                self.assertIn(b"\x1b[41m", wire)
        self.assertFalse((self.root / "skigame.dat").exists())
        self.assertTrue((self.root / "ski-rust.tsv").read_bytes().startswith(b"SKI2\n"))

    def test_ski_linefeed(self):
        # V6's od_get_key drops a lone LF. CR starts the race.
        wire, _ = self.launch("ski", [(b"[E] to Exit:", b"\nE"), (b"Goodbye from SKIGAME!", b"")],
                              fail=True)
        self.assertNotIn(b"Game Over", wire)

    def test_ski_avatar(self):
        (self.root / "avatar.py").write_text(f"""
import runpy
from opendoors import Door
ski = runpy.run_path({str(EXAMPLES / "ski.py")!r})
with Door() as door:
    door.avatar = True
    ski["Course"]().draw(door, door.terminal)
    door.print("done")
""")
        wire, _ = self.launch(str(self.root / "avatar"), [(b"done", b"")])
        self.assertIn(b"\xdf\x19\xdb\x0f\xfe\x19\xdb\x0e\xdf", wire)
        self.assertNotIn(b"\x1b[", wire)

    def test_ski_course(self):
        from unittest.mock import patch
        ski = runpy.run_path(str(EXAMPLES / "ski.py"))
        course = ski["Course"]()
        self.assertEqual((course.left, course.player, course.right), (1, 17, 32))
        course.steer("Q")
        course.steer("w")
        course.steer("a")
        self.assertEqual(course.player, 17)
        with patch("random.randrange", side_effect=[0, 99, 99, 0, 99]):
            course.advance()
            self.assertEqual((course.left, course.right, course.direction), (1, 32, -1))
            course.advance()
            self.assertEqual((course.left, course.right, course.direction), (1, 32, 1))
            course.score = 99
            self.assertTrue(course.advance())
            self.assertEqual((course.left, course.right), (3, 33))
            course.left, course.right = 49, 79
            course.score = 100
            course.advance()
            self.assertEqual((course.left, course.right, course.direction), (49, 79, -1))

    def test_ski_ranking(self):
        ski = runpy.run_path(str(EXAMPLES / "ski.py"))
        path = self.root / "ski-rust.tsv"
        records = "".join(f"{n}\tOld\t100\n" for n in range(15, 0, -1))
        path.write_bytes(("SKI2\n" + records).encode("utf-8"))
        self.assertFalse(ski["save"](0, "Below", path))
        self.assertTrue(ski["save"](15, "Tied", path))
        rows = ski["load"](path)
        self.assertEqual(len(rows), 15)
        self.assertEqual([r.name for r in rows[:2]], ["Tied", "Old"])
        self.assertGreater(rows[0].played, 100)
        self.assertEqual(rows[1].played, 100)

    @unittest.skipIf(os.name == "nt", "pipe local input on Unix")
    def test_local_ski(self):
        env = fixtures.clean_env()
        env.pop("OPENDOORS_LOCAL_DISPLAY", None)
        local = subprocess.run([*self.command("ski"), "--local", "--silent"],
                               input=b"E", env=env, cwd=self.root,
                               capture_output=True, timeout=5)
        self.assertEqual(local.returncode, 10)
        self.assertIn(b"Goodbye from SKIGAME!", local.stdout)

    def test_ski_scores(self):
        path = self.root / "ski-rust.tsv"
        path.write_bytes(b"SKI2\n123\tGrace\t1100000000\n")
        self.launch("ski", [(b"[E] to Exit:", b"H"), (b"Grace", b"\re"),
                            (b"Goodbye from SKIGAME!", b"")], fail=True)
        ski = runpy.run_path(str(EXAMPLES / "ski.py"))
        for invalid in (b"SKI1\n123\tGrace\n", b"SKI2\n12\tunfinished",
                        b"SKI2\n12\tAda\t4294967296\n", b"SKI2\n-1\tAda\t0\n"):
            path.write_bytes(invalid)
            with self.assertRaises(ValueError):
                ski["save"](42, "Bob", path)
            self.assertEqual(path.read_bytes(), invalid)
        self.launch("ski", [(b"[E] to Exit:", b"H"), (b"Unable to access high score file!", b"\re"),
                            (b"Goodbye from SKIGAME!", b"")], fail=True)

    def add(self):
        text, _ = self.launch("vote", [(MENU, b"AFruit?\rApple\rPear\r\rNY"), (MENU, b"E"),
                                       (b"Returning to BBS", b"")])
        self.assertIn(b"Enter Your Question (blank line cancels)", text)
        self.assertIn(b"Do you wish to save this new question?", text)
        self.assertEqual((self.root / "vote.qst").stat().st_size, 664)
        self.assertTrue((self.root / "VOTE.SYN").exists())

    def cast(self, node):
        return self.launch("vote", [(MENU, b"V12\r"), (b"TOTAL:", b"\r\rE"),
                                    (b"Returning to BBS", b"")], node=node, user=f"Voter {node}")

    def check_results(self, node, user, total):
        return self.launch("vote", [(MENU, b"V"), (b"You have voted on all the questions.", b"\rR1"),
                                    (f"TOTAL: {total}".encode(), b"\rQE"),
                                    (b"Returning to BBS", b"")], node=node, user=user)[0]

    def test_vote_creator(self):
        creator = runpy.run_path(str(EXAMPLES / "vote.py"))["creator_bytes"]
        self.assertEqual(creator("José🙂", "cp437"), b"Jos\x82?")
        self.assertEqual(creator("x" * 34 + "é", "utf-8"), b"x" * 34)
        self.assertEqual(creator("x" * 33 + "é", "utf-8"), b"x" * 33 + "é".encode())

    def test_vote(self):
        self.add()
        with ThreadPoolExecutor(2) as workers:
            list(workers.map(self.cast, (2, 3)))
        wire = self.check_results(4, "Voter 2", 2)
        self.assertIn(b"Question created by Ada on ", wire)
        self.assertIn(b"Response                        Votes  Percent  Graph", wire)
        self.assertIn(b"Pear                            2      100%     " + b"="*31, wire)
        users = (self.root / "vote.usr").read_bytes()
        self.assertEqual(len(users), 3 * 236)
        self.assertEqual([users[i+36] for i in range(0, len(users), 236)], [0, 1, 1])
        data = (self.root / "vote.qst").read_bytes()
        self.assertEqual(struct.unpack_from("<I", data, 560), (2,))
        self.assertEqual(struct.unpack_from("<I", data, 616), (2,))

    def test_vote_menu(self):
        wire, _ = self.launch("vote", [(b"", b"HNE"), (b"Returning to BBS", b"")])
        self.assertIn(b"Vote - OpenDoors 6.00 example program", wire)
        self.assertIn(b"[H] End call (hangup)", wire)
        self.assertIn(b"Are you sure you wish to hangup?", wire)
        self.assertIn(b"User has voted on 0 question(s)", (self.root/"vote.log").read_bytes())
        (self.root / "VOTE.asc").write_bytes(b"custom menu")
        self.launch("vote", [(b"custom menu", b"H"), (b"wish to hangup?", b"Y")])

    def test_vote_open(self):
        wire, _ = self.launch("vote", [
            (MENU, b"AFruit?\rApple\r\rYYR"),
            (b"no questions that you have voted on", b"\rV1"),
            (b"[A] to add your own response", b"9\r"),
            (b"not a valid response", b"\rA\rPear\r"),
            (b"TOTAL: 1", b"\r\rE"), (b"Returning to BBS", b""),
        ], ansi=True)
        self.assertIn(b"Pear", wire)
        self.assertIn(b"\xdc"*31, wire)
        log = (self.root/"vote.log").read_bytes()
        self.assertIn(b"User adding questions: Fruit?", log)
        self.assertIn(b"User has voted on 1 question(s)", log)

    def test_vote_pages(self):
        self.add()
        path = self.root / "vote.qst"
        row = path.read_bytes()
        path.write_bytes(b"".join(f"Question {i}".encode().ljust(72, b"\0") + row[72:]
                                  for i in range(1, 19)))
        (self.root / "door.cfg").write_text("ViewUnanswered Yes\n")
        wire, _ = self.launch("vote", [
            (MENU, b"RN"), (b"[Page 2]", b"1"),
            (b"Nobody has voted on this question yet.", b"\r"),
            (b"[P]revious page", b"P"), (b"[Page 1]", b"QVH2\r"),
            (b"TOTAL: 1", b"\rQE"), (b"Returning to BBS", b""),
        ])
        self.assertIn(b"H. Question 17", wire)
        self.assertIn(b"1. Question 18", wire)
        self.assertEqual((self.root / "vote.usr").read_bytes()[36+16], 1)

    def test_vote_last_slot(self):
        answers = b"".join(f"Option {n}\r".encode() for n in range(1, 15))
        self.launch("vote", [(MENU, b"APoll?\r" + answers + b"\rYYE")])

        def steps():
            yield MENU, b"V1A\r"
            yield b"Please enter your new answer", b""
            # A second node fills the last slot while Ada is typing.
            self.launch("vote", [(MENU, b"V1A\rBert\r"), (b"TOTAL: 1", b"\r\rE")],
                        user="Bert", node=2)
            yield b"", b"Ada\r"
            yield b"already has the maximum number of answers", b"\rE"
            yield b"Returning to BBS", b""

        self.launch("vote", steps())
        self.assertEqual((self.root / "vote.usr").read_bytes()[36], 0)
        poll = (self.root / "vote.qst").read_bytes()
        self.assertEqual(poll[520:525], b"Bert\0")
        self.assertEqual(struct.unpack_from("<I", poll, 616), (1,))
        self.launch("vote", [(MENU, b"V11\r"), (b"TOTAL: 2", b"\r\rE")])

    def test_vote_write_errors(self):
        (self.root / "vote.qst.new").mkdir()
        self.launch("vote", [(MENU, b"AX\rA\r\rNY"), (b"Unable to write to question file.", b"\rE"),
                             (b"Returning to BBS", b"")])
        self.assertFalse((self.root / "vote.qst").exists())

    def test_vote_user_error(self):
        (self.root / "vote.usr.new").mkdir()
        self.launch("vote", [(b"Unable to access user file. File may be locked or full.", b"\r")],
                    fail=True)

    def test_vote_errors(self):
        for path in ("vote.usr", "vote.qst"):
            record = self.root / path
            record.write_bytes(b"truncated")
            size = b"236-byte" if path == "vote.usr" else b"664-byte DOS"
            _, err = self.launch("vote", [(size + b" record format", b"\r")], fail=True)
            self.assertIn(b"record", err)
            self.assertEqual(record.read_bytes(), b"truncated")
            record.unlink()
        self.add()
        (self.root / "vote.qst.new").mkdir()
        old = (self.root / "vote.qst").read_bytes()
        self.launch("vote", [(MENU, b"V11\r"), (b"Unable to write", b"\rE")])
        self.assertEqual(old, (self.root / "vote.qst").read_bytes())
        self.assertEqual((self.root / "vote.usr").read_bytes()[36], 0)

    def test_c_vote(self):
        if not fixtures.NATIVE:
            self.skipTest("set PYTHON_DOOR_C_VOTE")
        self.add()
        self.launch("C", [(MENU, b"V1"), (b"Enter answer number", b"1\r"),
                          (b"TOTAL: 1", b"\r\rE")], user="Bert", node=2)
        self.check_results(3, "Bert", 1)
        self.cast(4)
        self.launch("C", [(MENU, b"R1"), (b"TOTAL: 2", b"\rQE")], user="Voter 4", node=5)
        users = (self.root / "vote.usr").read_bytes()
        self.assertCountEqual([users[i:i+36].split(b"\0", 1)[0] for i in range(0, len(users), 236)],
                              [b"Ada", b"Bert", b"Voter 4"])

    def test_rust_vote(self):
        if not os.environ.get("PYTHON_DOOR_RUST_VOTE"):
            self.skipTest("set PYTHON_DOOR_RUST_VOTE")
        self.launch("rust", [(b"", b"AFruit?\rApple\rPear\r\rNYE")], node=2, user="Bert")
        self.cast(3)
        self.launch("rust", [(b"", b"R1\r"), (b"Pear", b"QE")], node=4, user="Voter 3")
        self.check_results(5, "Voter 3", 1)

    def test_trivia(self):
        def round_(node):
            return self.launch("trivia", [(b"1/2", b"B"), (b"2/2", b"A"),
                                          (b"Score 2/2", b"")], node=node)
        with ThreadPoolExecutor(2) as pool:
            list(pool.map(round_, [2, 3]))
        round_(2)
        db = sqlite3.connect(self.root/"trivia.sqlite")
        self.addCleanup(db.close)
        self.assertEqual(db.execute("SELECT id, rounds, best FROM scores ORDER BY id").fetchall(),
                         [(b"ID-2", 2, 2), (b"ID-3", 1, 2)])
        db.execute("BEGIN EXCLUSIVE")
        self.launch("trivia", [(b"1/2", b"B"), (b"2/2", b"A"), (b"busy", b"")])
        db.rollback()
        self.assertEqual(db.execute("SELECT count(*) FROM scores").fetchone(), (2,))

    def test_wire(self):
        (self.root/"wire.py").write_text(r'''
from opendoors import Door, InputSource, KeyKind, SendError
from datetime import timedelta as td
with Door(errors="replace") as d:
    d.clear_screen()
    d.print("abc")
    screen = d.save_screen()
    d.clear_screen()
    d.restore_screen(screen)
    assert d.cell(0, 1).character == "b"
    d.write_encoded(b"100%\x00")
    e = d.read_event(td(seconds=2))
    assert e.source == InputSource.REMOTE and e.key.kind == KeyKind.UP
    try:
        d.read_raw(1,td(milliseconds=25))
    except TimeoutError:
        pass
    else:
        assert False
    data = b"X" * (16*1024*1024)
    try:
        d.write_raw(data,td())
    except SendError as e:
        assert isinstance(e.__cause__, TimeoutError)
        assert 0 < e.accepted < len(data) and e.unsent == data[e.accepted:]
    else:
        assert False
''', encoding="utf-8")
        self.launch(str(self.root/"wire"), [(b"100%\x00", b"\x1b[A")], ansi=True)

    def test_guest(self):
        game = runpy.run_path(str(EXAMPLES / "trivia.py"))
        self.assertIsNone(game["save"](None, 1, self.root/"guest.sqlite"))
        self.assertFalse((self.root/"guest.sqlite").exists())

    def test_collision(self):
        ski = runpy.run_path(str(EXAMPLES / "ski.py"))
        self.assertTrue(ski["inside"](17, 1, 31))
        self.assertFalse(ski["inside"](1, 1, 31))
        self.assertFalse(ski["inside"](32, 1, 31))
        for direction in (b"q", b"W"):
            wire, _ = self.launch("ski", [
                (b"[E] to Exit", b"\r" + direction * 32),
                (b"Your Score is: 0", b"\r"),
                (b"[E] to Exit", b"E"),
                (b"Goodbye from SKIGAME!", b""),
            ], fail=True)
            self.assertIn(b"!!! Game Over !!!", wire)

    def test_utf8(self):
        (self.root/"utf.py").write_text(r'''
from datetime import timedelta as td
from opendoors import Door

with Door(errors="replace") as door:
    door.println("é☃")
    assert door.read_key(td(milliseconds=200)) is None
    assert door.read_raw(1, td()) == b"\xc3"
    door.print("next")
    assert door.read_key(td(seconds=2)).char == "é"
    assert door.read_key(td(seconds=2)).char == "�"
    door.print("done")
''', encoding="utf-8")
        self.launch(str(self.root/"utf"), [("é?".encode(), b"\xc3"),
                                          (b"next", b"\xc3\xa9\xff"), (b"done", b"")],
                    encoding="UTF-8")

    def test_expiry(self):
        (self.root/"expiry.py").write_text(r'''
from datetime import timedelta as td
from opendoors import Door, ExitReason, Inactivity, SessionEnded, NotificationKind
with Door(notifications=True) as door:
    door.inactivity = Inactivity(td(seconds=1))
    door.reset_inactivity()
    try:
        door.read_event(td(seconds=4))
    except SessionEnded:
        assert door.exit_info.reason is ExitReason.INACTIVITY
        assert door.exit_info.hangup
        assert NotificationKind.SESSION_ENDING in [e.kind for e in door.drain_notifications()]
        try:
            door.poll()
        except SessionEnded:
            pass
        else:
            assert False
    else:
        assert False
''', encoding="utf-8")
        self.launch(str(self.root/"expiry"), [])

    def test_contender(self):
        # Each caller needs a distinct remote node. Local sessions all
        # have the same reservation identity, regardless of node number.
        (self.root/"contest.py").write_text(r'''
from datetime import timedelta as td
from pathlib import Path
from time import monotonic, sleep
from opendoors import Door

with Door(registry="race.syn") as d:
    def wait(name):
        deadline = monotonic() + 5
        while not Path(name).exists():
            assert monotonic() < deadline
            sleep(.01)

    def hold():
        Path("ready").touch()
        wait("release")

    if d.system.node == 1:
        d.with_reservation("busy", hold, td(seconds=2))
    else:
        wait("ready")
        for timeout in (td(), td(milliseconds=40)):
            try:
                d.with_reservation("busy", lambda: 1, timeout)
            except TimeoutError:
                continue
            assert False
        Path("release").touch()
        assert d.with_reservation("busy", lambda: True, td(seconds=2))
''', encoding="utf-8")
        with ThreadPoolExecutor(2) as pool:
            list(pool.map(lambda n: self.launch(str(self.root/"contest"), [], node=n), [1, 2]))

    def test_menu(self):
        (self.root/"choice.ans").write_bytes(b"choose")
        (self.root/"operator.py").write_text(r'''
from opendoors import Door

with Door() as door:
    assert door.menu("choice", "AB") == "B"
    assert isinstance(door.can_page(), bool)
    door.print("cancel page")
    door.page_sysop()
    door.print("returned")
    # Keep the socket open until the client has received the final output.
    assert door.read_key().char == "K"
''', encoding="utf-8")
        self.launch(str(self.root/"operator"), [(b"choose", b"b"), (b"cancel page", b""),
                                               (b"Blank line to cancel", b"\r"),
                                               (b"returned", b"K")], ansi=True)

    def test_line_endings(self):
        (self.root/"lines.py").write_text(r"""
from datetime import timedelta
from opendoors import Door
with Door() as d:
    d.print("first")
    assert d.read_line(8) == "a"
    assert d.read_key(timedelta(milliseconds=20)) is None
    d.print("second")
    assert d.read_line(8) == "b"
    assert d.read_line(8) == ""
    assert d.read_line(8) == "c"
    assert d.read_key().char == "K"
    assert d.read_line(8) == "d"
    assert d.read_raw(1, timedelta(seconds=2)) == b"\n"
    assert d.read_key().char == "\n"
""", encoding="utf-8")
        self.launch(str(self.root/"lines"), [(b"first", b"a\r"),
                                            (b"second", b"\nb\n\nc\r\nKd\r\n\n")])
