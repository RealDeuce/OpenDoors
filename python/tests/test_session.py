"""Run each native session in a new process, never on live BBS data."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import textwrap
import unittest


def environment():
    env = os.environ.copy()
    for key in ("BBSDEV_DRP", "BBS", "TASK", "RA", "SBBSNNUM", "DORINFO",
                "DOOR", "PCBOARD", "OPENDOORS_TELNET_BINARY"):
        env.pop(key, None)
    env["OPENDOORS_LOCAL_DISPLAY"] = "off"
    return env


class Sessions(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)

    def child(self, code, status=0):
        result = subprocess.run(
            [sys.executable, "-I", "-c", textwrap.dedent(code)],
            cwd=self.root, env=environment(), stdin=subprocess.DEVNULL,
            capture_output=True, timeout=10,
        )
        self.assertEqual(result.returncode, status, result)
        return result

    def test_local(self):
        self.child("""
            from opendoors import Door, OwnershipError
            config = Door.from_args(["--local", "--silent"], name="Test", version="1")
            with config as door:
                assert isinstance(door.user.name, str)
                door.println("Hello!")
                door.poll()
            try:
                door.poll()
            except OwnershipError:
                pass
            else:
                assert False
        """)

    def test_validation(self):
        self.child("""
            import os
            from datetime import timedelta
            from opendoors import Door, OwnershipError
            for options in [dict(name="x"*40), dict(node=0), dict(node=True),
                            dict(drop="a"*60), dict(version="a\\0b"),
                            dict(max_time=timedelta(seconds=12)), dict(errors="ignore")]:
                try:
                    with Door(local=True, silent=True, **options):
                        assert False
                except (TypeError, ValueError):
                    pass
            for argv, expected in [(["--help"], 0), (["--node","0"],2)]:
                try:
                    Door.from_args(argv)
                except SystemExit as exc:
                    assert exc.code == expected
                else:
                    assert False
            os.environ["BBSDEV_DRP"] = "invalid"
            with Door.from_args(["--drop", "none", "--local", "--silent"]) as d:
                d.close()
            try:
                with Door(local=True):
                    assert False
            except OwnershipError:
                pass
        """)

    def test_thread(self):
        self.child("""
            import copy, importlib, pickle, threading, opendoors
            with opendoors.Door(local=True, silent=True) as d:
                failures = []
                def work():
                    for func in (d.poll, d.close, d.hangup, opendoors.Door(local=True).__enter__):
                        try:
                            func()
                        except opendoors.OwnershipError:
                            failures.append(True)
                t = threading.Thread(target=work)
                t.start()
                t.join()
                assert len(failures) == 4
                for func in (copy.copy, copy.deepcopy, pickle.dumps):
                    try:
                        func(d)
                    except TypeError:
                        continue
                    assert False
                importlib.reload(opendoors)
                d.poll()
                d.hangup()
        """)

    def test_exceptions(self):
        self.child("""
            from opendoors import Door, OwnershipError
            d = Door(local=True, silent=True)
            try:
                with d:
                    raise KeyboardInterrupt
            except KeyboardInterrupt:
                pass
            try:
                d.poll()
            except OwnershipError:
                pass
            else:
                assert False
        """)

    def test_fatal(self):
        result = self.child("""
            from opendoors import Door
            with Door(silent=True):
                raise AssertionError()
        """, 1)
        self.assertNotIn(b"Traceback", result.stderr)

    def test_data(self):
        self.child("""
            from datetime import timedelta as td
            from opendoors import Door, Inactivity, Connection, Encoding
            with Door(local=True, silent=True, node=8) as d:
                user = d.user
                assert d.system.node == 8
                assert d.terminal.columns == 80 and d.terminal.encoding == Encoding.CP437
                assert d.connection == Connection.LOCAL
                d.time_remaining = td(minutes=7)
                assert d.time_remaining == td(minutes=7)
                d.inactivity = Inactivity(td(seconds=45), td(seconds=5))
                assert d.inactivity.timeout == td(seconds=45)
                for value in (-1, 65535, 1.5):
                    try:
                        d.inactivity = Inactivity(td(seconds=value))
                    except ValueError:
                        continue
                    assert False
            assert isinstance(user.name_bytes, bytes)
        """)

    def test_caller(self):
        self.child(r"""
            import os
            from pathlib import Path
            from opendoors import Door
            p = Path("BBSDEV.DRP")
            data="1.0\nlocal\n\nRenée\n🔑:42\n100\n33\nY\nN\n1.332\n\nIBM437\nen-US\nBBS 1.0\nThe Café\nJörg\n65535\n7\nN\n".encode()
            p.write_bytes(data)
            os.environ["BBSDEV_DRP"] = str(p.absolute())
            with Door(silent=True, node=5) as d:
                assert d.user.name == "Renée" and d.user.id == "🔑:42".encode()
                assert d.system.node == 7 and d.terminal.rows == 33
            assert p.read_bytes() == data
        """)

    def test_double_error(self):
        self.child(r"""
            from pathlib import Path
            from opendoors import Door, NativeError
            gap = ["0"] * 31
            for i, text in {0:"COM0:STDIO", 2:"8N1", 3:"3", 4:"N", 9:"Fixture Caller",
                    10:"Café", 11:"555-1212", 12:"555-1213", 13:"unused", 14:"42",
                    18:"60", 19:"GR", 20:"30", 23:"plain protocol", 24:"01-02-24", 25:"17"}.items():
                gap[i] = text
            p = Path("door.sys")
            p.write_bytes(("\n".join(gap)+"\n").encode("cp437"))
            try:
                with Door(drop=p, silent=True) as d:
                    assert d.user.location == "Café"
                    p.unlink()
                    p.mkdir()
                    raise KeyboardInterrupt
            except BaseExceptionGroup as group:
                body, cleanup = group.exceptions
                assert isinstance(body, KeyboardInterrupt)
                assert isinstance(cleanup, NativeError) and cleanup.args[0] == "shutdown"
                assert cleanup.operation == "shutdown" and isinstance(cleanup.code, int)
                assert cleanup.args == (cleanup.operation, cleanup.code)
            else:
                assert False
        """)

    def test_screen(self):
        self.child(r"""
            from opendoors import Door, Color, Rect, Destination, Unsupported
            with Door(local=True, silent=True) as d:
                d.clear_screen()
                d.set_color(Color.YELLOW, Color.BLUE)
                d.print("42% `red`")
                assert d.cursor == (0,9) and d.cell(0,2).attribute == 0x1e
                d.set_attribute(7)
                d.set_cursor(1,0)
                d.println("é┌─┐")
                assert d.cell(1,2).character == "─"
                for f, error in [(lambda: d.print("abc☃"), UnicodeError),
                                 (lambda: d.write_encoded(b"x", Destination.LOCAL), Unsupported),
                                 (lambda: d.write_emulated(b"\x00"), ValueError),
                                 (lambda: d.draw_box(Rect(3,2,1,2)), ValueError)]:
                    try:
                        f()
                    except error:
                        continue
                    assert False
                assert d.cursor == (2,0)
                d.write_emulated(b"\x1b[3;1Hxyz")
                assert d.cell(2,0).character == "x"
                d.set_cursor(2,1)
                d.clear_line()
                d.scroll(Rect(0,0,4,2), 1)
                assert d.cell(0,0).character == "é"
                d.draw_box(Rect(1,4,9,9))
        """)

    def test_wait(self):
        self.child("""
            from datetime import timedelta as td
            import threading, time
            from opendoors import Door
            with Door(local=True, silent=True) as d:
                assert not d.key_pending()
                d.reset_inactivity()
                d.clear_input()
                assert d.read_key(timeout=td()) is None
                for bad in (td(microseconds=-1), td(days=500)):
                    try: d.read_event(timeout=bad)
                    except ValueError: continue
                    assert False
                # Exclude worker startup from the timed read on busy runners.
                ready = threading.Barrier(2)
                done = threading.Event()
                def advance():
                    ready.wait()
                    time.sleep(0.025)
                    done.set()
                t = threading.Thread(target=advance)
                t.start()
                ready.wait()
                before = time.monotonic()
                assert d.read_event(timeout=td(milliseconds=500)) is None
                elapsed = time.monotonic() - before
                assert elapsed >= 0.47, elapsed
                assert done.is_set(), "worker did not run during read_event"
                t.join()
                d.sleep(td(milliseconds=5))
        """)

    @unittest.skipIf(os.name == "nt", "uses POSIX SIGINT")
    def test_interrupt(self):
        self.child("""
            import os, signal, threading
            from opendoors import Door, OwnershipError
            with Door(local=True, silent=True) as d:
                def interrupt(*_):
                    try:
                        d.poll()
                    except OwnershipError:
                        raise KeyboardInterrupt
                    raise AssertionError("entered a busy session")
                signal.signal(signal.SIGINT, interrupt)
                t = threading.Timer(.15, lambda: os.kill(os.getpid(), signal.SIGINT))
                t.start()
                try:
                    d.read_key()
                except KeyboardInterrupt:
                    pass
                t.join()
                d.poll()
        """)

    @unittest.skipIf(os.name == "nt", "pipe local input on Unix")
    def test_line(self):
        env = environment()
        del env["OPENDOORS_LOCAL_DISPLAY"]
        result = subprocess.run([sys.executable, "-I", "-c", textwrap.dedent("""
            from opendoors import Door
            with Door(local=True,silent=True) as d:
                assert d.read_line(2) == "ab"
                assert d.answer("YN") == "Y"
        """)], input=b"ac\x08bd\ry", capture_output=True,
            env=env, cwd=self.root, timeout=5)
        self.assertEqual(result.returncode, 0, result)

    def test_services(self):
        self.child("""
            from opendoors import Door, NotificationKind, Inactivity, OwnershipError
            from datetime import timedelta as td
            with Door(local=True, silent=True, registry="test.syn",
                      notifications=True, log_file="test.log") as d:
                d.log("Hello 100%")
                assert d.menu("absent", "y") is None
                def work():
                    try: d.poll()
                    except OwnershipError: return 42
                assert d.with_reservation("Lock",work, timeout=td(seconds=1)) == 42
                try:
                    d.with_reservation("Lock", lambda: 1/0)
                except ZeroDivisionError:
                    pass
                else:
                    assert False
                assert d.with_reservation("Lock",work) == 42
                d.inactivity = Inactivity(td(seconds=5), td(seconds=5))
                d.reset_inactivity()
                d.sleep(td(milliseconds=1300))
                assert any(n.kind == NotificationKind.TIME_MESSAGE for n in d.drain_notifications())
                assert not d.drain_notifications()
        """)
        self.assertIn(b"Hello 100%", (self.root/"test.log").read_bytes())

    def test_raw_local(self):
        self.child("""
            from opendoors import Door, SendError, OwnershipError, Unsupported
            with Door(local=True, silent=True) as d:
                assert d.telnet_binary is None
                with d.suppress_unsolicited_output():
                    try:
                        with d.suppress_unsolicited_output():
                            d.close()
                    except OwnershipError:
                        pass
                    else:
                        assert False
                    d.poll()
                assert d.read_raw(0) == b"" and d.write_raw(b"") == 0
                try:
                    d.write_raw(b"abc")
                except SendError as exc:
                    assert exc.accepted == 0 and exc.unsent == b"abc"
                    assert isinstance(exc.__cause__, Unsupported)
                else:
                    assert False
        """)

    def test_foreign_scope(self):
        self.child("""
            import threading
            from opendoors import Door, OwnershipError
            with Door(local=True, silent=True) as d:
                errors = []
                def attempt():
                    try:
                        with d.suppress_unsolicited_output():
                            pass
                    except OwnershipError:
                        errors.append(True)
                with d.suppress_unsolicited_output():
                    t = threading.Thread(target=attempt)
                    t.start()
                    t.join()
                assert errors
        """)

    def test_order(self):
        self.child("""
            from opendoors import Door, OwnershipError
            with Door(local=True, silent=True) as d:
                outer, inner = (d.suppress_unsolicited_output() for _ in range(2))
                outer.__enter__()
                inner.__enter__()
                try:
                    outer.__exit__(None, None, None)
                except OwnershipError:
                    pass
                else:
                    assert False
                inner.__exit__(None, None, None)
                d.poll()
        """)

    def test_cli(self):
        self.child("""
            from opendoors import Door
            for args in (['-n','+2'], ['--time','1_2'], ['-l','-d','']):
                try:
                    Door.from_args(args)
                except SystemExit as e:
                    assert e.code == 2
                else:
                    assert False, args
        """)

    def test_door32(self):
        self.child(r"""
            from opendoors import Door, Encoding
            from datetime import timedelta
            from pathlib import Path
            p = Path("door32.sys")
            text = b"0\n0\n0\nBBS\n17\nFixture Caller\nFixture Alias\n42\n60\n1\n3\n"
            p.write_bytes(text)
            with Door.from_args(["-l","--drop",str(p),"--silent"]) as d:
                assert d.user.id == b"17:Fixture Caller"
                assert d.time_remaining == timedelta(hours=1)
                d.time_remaining = timedelta(minutes=2)
                Path("banner.ans").write_bytes(b"banner")
                d.send_file("banner")
            assert p.read_bytes() == text
        """)

    def test_abandoned(self):
        self.child("""
            import gc, threading
            from opendoors import Door, OwnershipError
            doors = [Door(local=True, silent=True).__enter__()]
            def collect():
                doors.clear()
                gc.collect()
            t = threading.Thread(target=collect)
            t.start()
            t.join()
            try:
                with Door(local=True, silent=True): pass
            except OwnershipError:
                pass
            else:
                assert False
        """)

    def test_rect_edges(self):
        self.child("""
            from opendoors import Door, Rect
            with Door(local=True, silent=True) as d:
                for rect in (Rect(True, 0, 4, 2), Rect(0, 0, 65536, 2)):
                    try:
                        d.draw_box(rect)
                    except (ValueError, TypeError):
                        continue
                    assert False
        """)

    def test_local_replacement(self):
        self.child("""
            from opendoors import Door
            with Door(local=True, silent=True, errors="replace") as d:
                d.clear_screen()
                d.println("☃")
                assert d.cell(0, 0).character == "?"
                for f in (lambda: d.print(b"hello"), lambda: d.write_encoded("hello"),
                          lambda: d.write_emulated("hello"), lambda: d.set_cursor(True, 0)):
                    try: f()
                    except TypeError: continue
                    assert False
        """)

    def test_scope_exit_ownership(self):
        self.child("""
            from threading import Thread
            from opendoors import Door, OwnershipError
            with Door(local=True, silent=True, registry="scope.syn") as d:
                for nested in (False, True):
                    outer = d.suppress_unsolicited_output()
                    outer.__enter__()
                    scope = outer
                    if nested:
                        scope = d.suppress_unsolicited_output()
                        scope.__enter__()
                    rejected = []
                    def attempt():
                        try:
                            scope.__exit__(None, None, None)
                        except OwnershipError:
                            rejected.append(True)
                    t = Thread(target=attempt)
                    t.start()
                    t.join()
                    d.with_reservation("scope", attempt)
                    assert len(rejected) == 2, rejected
                    scope.__exit__(None, None, None)
                    if nested:
                        outer.__exit__(None, None, None)
                    with d.suppress_unsolicited_output():
                        d.poll()
        """)

    def test_scope_reentry(self):
        self.child("""
            from opendoors import Door, OwnershipError
            with Door(local=True, silent=True) as d:
                scope = d.suppress_unsolicited_output()
                with scope:
                    try:
                        with scope: pass
                    except OwnershipError:
                        pass
                    else:
                        assert False
                try:
                    with scope: pass
                except OwnershipError:
                    pass
                else:
                    assert False
        """)

    def test_sleep_none(self):
        self.child("""
            from opendoors import Door
            from threading import Timer
            from _thread import interrupt_main
            with Door(local=True, silent=True) as d:
                watchdog = Timer(1, interrupt_main)
                watchdog.start()
                try:
                    d.sleep(None)
                except TypeError as exc:
                    assert "duration" in str(exc)
                finally:
                    watchdog.cancel()
                    watchdog.join()
                d.poll()
        """)

    def test_public_validation(self):
        self.child("""
            from datetime import timedelta
            from opendoors import Door, Rect, Inactivity, Color
            failures = []
            def check(name, call, error=TypeError):
                try: call()
                except Exception as exc:
                    if not isinstance(exc, error) or name not in str(exc):
                        failures.append((name, repr(exc)))
                else:
                    failures.append((name, "accepted"))
            for flag in ("local", "silent", "notifications"):
                for value in ("false", 0, 1, None):
                    check(flag, lambda: Door(**{flag: value}))
            check("node", lambda: Door(node=True))
            check("max_time", lambda: Door(max_time=timedelta(seconds=3)), ValueError)
            with Door(local=True, silent=True) as d:
                for bad in (True, False, 0.0, 1.0):
                    check("foreground", lambda: d.set_color(bad, Color.BLUE))
                    check("background", lambda: d.set_color(Color.BLUE, bad))
                d.set_color(14, 1)
                d.print("X")
                assert d.cell(0, 0).attribute == 0x1e
                check("rect", lambda: d.draw_box((0, 0, 4, 4)))
                check("rect", lambda: d.scroll(None, 1))
                check("left", lambda: d.draw_box(Rect(True, 0, 4, 4)))
                check("distance", lambda: d.scroll(Rect(0, 0, 4, 4), True))
                check("inactivity", lambda: setattr(d, "inactivity", 30))
                check("warning", lambda: setattr(d, "inactivity", Inactivity(timedelta(), None)))
                check("time_remaining", lambda: setattr(d, "time_remaining", 0))
                check("row", lambda: d.set_cursor(True, 0))
                check("column", lambda: d.cell(0, -1), ValueError)
                check("attribute", lambda: d.set_attribute(256), ValueError)
                check("max_bytes", lambda: d.read_line(0), ValueError)
                check("timeout", lambda: d.read_key(1))
                check("size", lambda: d.read_raw(-1), ValueError)
                check("data", lambda: d.write_raw("x"))
            assert not failures, failures
        """)

    def test_scope_decorator(self):
        self.child("""
            from opendoors import Door, OwnershipError
            with Door(local=True, silent=True) as d:
                @d.suppress_unsolicited_output()
                def protected():
                    try:
                        d.close()
                    except OwnershipError:
                        return 42
                    assert False
                assert protected() == protected() == 42
                d.poll()
        """)

    def test_scope_cleanup(self):
        self.child("""
            from opendoors import Door, OwnershipError
            with Door(local=True, silent=True) as d:
                outer = d.suppress_unsolicited_output()
                inner = d.suppress_unsolicited_output()
                try:
                    with outer:
                        inner.__enter__()
                        raise KeyboardInterrupt
                except BaseExceptionGroup as group:
                    body, cleanup = group.exceptions
                    assert isinstance(body, KeyboardInterrupt)
                    assert isinstance(cleanup, OwnershipError)
                else:
                    assert False
                inner.__exit__(None, None, None)
                d.poll()
        """)
