"""Use the same socket, transcript and storage checks as Rust."""
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import sqlite3
import sys

ROOT = Path(__file__).resolve().parents[2]
EXAMPLES = ROOT / "python/examples"
sys.path.insert(0, str(ROOT / "rust/tools"))
import test_examples as fixtures
sys.path.pop(0)

fixtures.EXTENDED = True
fixtures.NATIVE = os.environ.get("PYTHON_DOOR_C_VOTE")


class Doors(fixtures.Examples):
    def command(self, program):
        if program == "C":
            return super().command(program)
        if program == "rust":
            return [os.environ["PYTHON_DOOR_RUST_VOTE"]]
        return [sys.executable, "-I", EXAMPLES / (program + ".py")]

    def test_rust_vote(self):
        if not os.environ.get("PYTHON_DOOR_RUST_VOTE"):
            self.skipTest("set PYTHON_DOOR_RUST_VOTE")
        self.add()
        self.launch("rust", [(b"[E]xit", b"V1\r1\r"), (b"Vote recorded", b"E")],
                    node=2, user="Bert")
        self.cast(3)
        self.launch("vote", [(b"[E]xit", b"V1\r"), (b"Already voted", b"R1\r"),
                             (b"Total 2", b"E")], node=4, user="Bert")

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
        import runpy
        game = runpy.run_path(str(EXAMPLES / "trivia.py"))
        self.assertIsNone(game["save"](None, 1, self.root/"guest.sqlite"))
        self.assertFalse((self.root/"guest.sqlite").exists())

    def test_collision(self):
        import runpy
        ski = runpy.run_path(str(EXAMPLES / "ski.py"))
        self.assertTrue(ski["inside"](15, 10, 10))
        self.assertFalse(ski["inside"](20, 10, 10))
        self.launch("ski", [(b"Steer", b"a"*30), (b"Final score 0", b"")])

    def test_utf8(self):
        (self.root/"utf.py").write_text(r'''
from datetime import timedelta as td
from opendoors import Door, Unsupported

with Door(errors="replace") as door:
    door.println("é☃")
    assert door.read_key(td(milliseconds=200)) is None
    try:
        door.read_raw(1, td())
    except Unsupported:
        pass
    else:
        assert False
    door.print("next")
    assert door.read_key(td(seconds=2)).char == "é"
    assert door.read_key(td(seconds=2)).char == "�"
    door.print("done")
''', encoding="utf-8")
        self.launch(str(self.root/"utf"), [("é?".encode(), b"\xc3"),
                                          (b"next", b"\xa9\xff"), (b"done", b"")],
                    encoding="UTF-8")

    def test_expiry(self):
        (self.root/"expiry.py").write_text(r'''
from datetime import timedelta as td
from opendoors import Door, Inactivity, SessionEnded, NotificationKind
with Door(notifications=True) as door:
    door.inactivity = Inactivity(td(seconds=1))
    door.reset_inactivity()
    try:
        door.read_event(td(seconds=4))
    except SessionEnded:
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
    door.print("cancel page")
    door.page_sysop()
    door.print("returned")
''', encoding="utf-8")
        self.launch(str(self.root/"operator"), [(b"choose", b"b"), (b"cancel page", b"\r"),
                                               (b"returned", b"")], ansi=True)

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
