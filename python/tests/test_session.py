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
    for key in ("BBSDEV_DRP", "DOORDROP_INI", "BBS", "TASK", "RA", "SBBSNNUM", "DORINFO",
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

    def test_selection(self):
        self.child("""
            import opendoors as od
            assert od.HEADER_VERSION >= (6, 6, 0)
            assert od.Geometry(80,25,23,*([od.SizeSource.ASSUMED]*3)).fits(80,24)
            assert not od.Geometry(80,25,23,*([od.SizeSource.ASSUMED]*3)).fits(0,0)
            page = od.Selection(8, False)
            assert page and not page.selected and page.index == 8
            assert tuple(page) == (8, False)
            choice = od.Selection(0, True)
            assert choice and choice.selected and tuple(choice) == (0, True)
            with od.Door(local=True,silent=True) as d:
                assert not d.launch_info.has_source_key
                assert not d.launch_info.source_number
            assert d.exit_info == od.exit_info() and d.exit_info is not None
            assert od.Door().exit_info is None
            assert od.AsyncDoor().exit_info is None
        """)

    def test_inspect_dropfile(self):
        path = self.root / "DOOR32.SYS"
        path.write_bytes(b"0\nunused\n0\nBBS\n2147483647\nRen\x82e\nRealDeuce\n42\n50\n1\n7\n")
        self.child("""
            from opendoors import DropFileFormat, DropRecord
            record = DropRecord.detect("DOOR32.SYS", DropFileFormat.DOOR32)
            assert record.number == "2147483647"
            assert record.name == "Renée" and record.name_bytes == b"Ren\\x82e"
            assert record.alias == "RealDeuce"
            from dataclasses import replace
            try:
                replace(record, number="42")
            except (TypeError, ValueError):
                pass
            else:
                raise AssertionError("identity differs from the saved record")
        """)

    def test_file_lock(self):
        self.child("""
            from datetime import timedelta
            from opendoors import FileLock
            acquired = FileLock.try_acquire("Ω.lock", native=True)
            assert acquired is not None
            with acquired:
                assert FileLock.try_acquire("Ω.lock", shared=True, native=True) is None
            try:
                FileLock.try_acquire("missing/Ω.lock")
            except OSError as error:
                assert error.filename == "missing/Ω.lock"
            else:
                raise AssertionError("missing directory reported as contention")
            with FileLock("Ω.lock", native=True):
                pass
            try:
                FileLock("missing/Ω.lock", native=True)
            except OSError as error:
                assert error.filename == "missing/Ω.lock" and error.errno and "open" in str(error)
            else:
                raise AssertionError("missing parent")
            with FileLock("test.lck", shared=True) as first:
                with FileLock("test.lck", shared=True):
                    first.close()
                    try:
                        FileLock("test.lck", timeout=timedelta())
                    except TimeoutError:
                        pass
                    else:
                        raise AssertionError("released second reader")
            with FileLock("test.lck", timeout=timedelta()):
                pass
        """)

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

    def test_exit_snapshot(self):
        self.child("""
            from opendoors import Door, ExitReason, exit_info
            seen = []
            with Door(local=True, silent=True, before_exit=lambda: seen.append(exit_info())) as door:
                assert door.exit_info is None
                from datetime import timedelta
                for invalid in (timedelta(seconds=-1), timedelta(microseconds=1),
                                timedelta(seconds=2**32)):
                    try:
                        door.set_door_time_limit(invalid)
                    except ValueError:
                        pass
                    else:
                        raise AssertionError(invalid)
                door.set_door_time_limit(timedelta(minutes=1))
                door.set_door_time_limit(timedelta())
                from opendoors import TimeSource
                door.set_door_messages("Warning", "End")
                door.set_door_deadline(timedelta(seconds=30))
                assert door.time_budget().source == TimeSource.DOOR
                door.clear_door_deadline()
                door.set_silent(False)
                assert not door.launch_settings.silent
                door.set_silent(True)
            assert door.writeback_info.code == 0
            assert door.writeback_info.code == 0 and door.writeback_info.path is None
            info = door.exit_info
            assert seen == [info] and info == exit_info()
            assert info.reason is ExitReason.EXPLICIT and info.errorlevel == 0
            assert not info.hangup and info.minutes_remaining == 60
            assert info.ansi and not info.rip
        """)

    def test_application_args(self):
        self.child("""
            import argparse
            from opendoors import Door, LaunchOverrides, add_arguments
            parser = argparse.ArgumentParser(allow_abbrev=False)
            parser.add_argument("--maintain", action="store_true")
            add_arguments(parser)
            help = parser.format_help()
            assert "--maintain" in help and "--time-left" in help
            assert parser.parse_args(["--maintain"]).maintain
            for flags in (["--rows", "0"], ["--local", "--socket", "7"]):
                try:
                    Door.from_namespace(parser.parse_args(flags))
                except ValueError:
                    pass
                else:
                    raise AssertionError(flags)
            args = parser.parse_args(["--drop", "missing", "--local", "--silent",
                                      "--node", "9", "--username", "Caller", "--rows", "33"])
            with Door.from_namespace(args, overrides=LaunchOverrides(username="Guest")) as d:
                assert d.system.node == 9 and d.user.name == "Guest"
                assert d.terminal.rows == 33 and d.launch_settings.silent
            assert args.username == "Caller"
        """)

    def test_validation(self):
        self.child("""
            import os
            from datetime import timedelta
            from opendoors import Door, OwnershipError
            for options in [dict(name="x"*40), dict(node=-1), dict(node=True), dict(eof_policy=True),
                            dict(version="a\\0b"),
                            dict(max_time=timedelta(seconds=12)), dict(errors="ignore")]:
                try:
                    with Door(local=True, silent=True, **options):
                        assert False
                except (TypeError, ValueError):
                    pass
            for argv, expected in [(["--help"], 0), (["--local", "--socket", "7"],2)]:
                try:
                    Door.from_args(argv)
                except SystemExit as exc:
                    assert exc.code == expected
                else:
                    assert False
            os.environ["BBSDEV_DRP"] = "invalid"
            with Door.from_args(["--drop", "none", "--local", "--silent"]) as d:
                assert d.system.node == 0
                d.close()
            try:
                with Door(local=True):
                    assert False
            except OwnershipError:
                pass
        """)

    def test_thread(self):
        self.child("""
            import copy, importlib, os, pickle, threading, opendoors
            with opendoors.Door(local=True, silent=True, host_managed_sighup=os.name == 'posix') as d:
                failures = []
                def work():
                    if os.name == 'posix':
                        opendoors.Door.notify_hangup()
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
            with Door(silent=True, node=0, encoding=Encoding.CP437) as d:
                assert d.launch_info.local
                budget = d.time_budget()
                assert budget.sampled_at <= d.elapsed and budget.source == d.time_budget().source
                user = d.user
                assert d.system.node == 0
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

    def test_doordrop_identity(self):
        for saved in (True, False):
            for number, key in (("42", ""), ("", ""), ("42", "42"), ("", "Ada")):
                with self.subTest(saved=saved, number=number, key=key):
                    fields = ("FILE_TIME=2026-10-31T12:00:00\nSYS_SOFTWARE=Host\n"
                              "SYS_NAME=BBS\nSYS_OP=Operator\nSYS_NODE_NUM=3\n"
                              "[comm]\nCOMM_TYPE=local\n[user]\nUSER_REALNAME=Ada\n")
                    if number:
                        fields += f"USER_NUMBER={number}\n"
                    if key:
                        fields += f"USER_KEY={key}\n"
                    (self.root / "DOORDROP.INI").write_text(fields)
                    self.child(f"""
                        import opendoors as od
                        import os
                        os.environ["DOORDROP_INI"] = os.path.abspath("DOORDROP.INI")
                        record = od.DropRecord.detect("DOORDROP.INI") if {saved} else None
                        with od.Door(silent=True, record=record) as d:
                            info = d.launch_info
                            assert info.source_number == {number!r}, info
                            assert info.source_id == {key or number!r}, info
                            assert info.has_source_key is {bool(key)}, info
                            assert d.user.id == {key.encode() or None!r}
                    """)

    def test_doordrop(self):
        self.child(r"""
            import os
            from pathlib import Path
            from opendoors import Door, DropFileFormat
            p = Path("custom.record")
            data = ("[file]\nFILE_TIME=2026-10-31T12:00:00\nFILE_UTF8=1\n"
                    "[system]\nSYS_SOFTWARE=Host\nSYS_NAME=Café\nSYS_OP=Jörg\nSYS_NODE_NUM=3\n"
                    "[comm]\nCOMM_TYPE=local\n[user]\nUSER_REALNAME=Renée\nUSER_ALIAS=猫\n"
                    "USER_KEY=Case-42\n[terminal]\nTERM_TYPE=ansi\n[x-sbbs]\nX_SBBS_LEVEL=42\n").encode()
            p.write_bytes(data)
            os.environ["DOORDROP_INI"] = str(p.absolute())
            with Door(silent=True) as d:
                assert d.user.name == "Renée" and d.user.alias == "猫"
                assert d.user.security == 42 and d.user.id == b"Case-42"
                assert d.system.name == "Café"
                assert d.drop_file_info.format == DropFileFormat.DOOR_DROP
            assert p.read_bytes() == data
        """)

    def test_explicit_drop(self):
        self.child(r"""
            import os
            from pathlib import Path
            from opendoors import Door, DropFileFormat
            p = Path("DoorDrop.Ini")
            p.write_text("FILE_TIME=2026-10-31T12:00:00\nSYS_SOFTWARE=Host\nSYS_NAME=BBS\n"
                         "SYS_OP=Operator\nSYS_NODE_NUM=3\nCOMM_TYPE=local\n"
                         "TERM_COLS=80\nTERM_ROWS=36\n")
            os.environ.update(BBSDEV_DRP="ignored", DOORDROP_INI="ignored")
            with Door.from_args(["--silent", "--drop", str(p), "--columns", "100"]) as d:
                assert d.drop_file_info.format == DropFileFormat.DOOR_DROP
                assert (d.terminal.columns, d.terminal.rows) == (100, 36)
                assert d.system.node == 3
        """)
        self.child(r"""
            from pathlib import Path
            from opendoors import Door, LaunchOverrides
            p = Path("BBSDEV.DRP")
            p.write_text("1.0\nlocal\n\nCaller\n42\n80\n25\nY\nN\n1.332\n\nIBM437\nen-US\nBBS\nHost\nSysop\n42\n7\nN\n")
            with Door.from_args(["--silent", "--drop", "DoorDrop.Ini"], overrides=LaunchOverrides(drop=p)) as d:
                assert d.user.name == "Caller" and d.system.node == 7
        """)

    def test_long_drop_paths(self):
        for source in ("file", "directory", "environment"):
            with self.subTest(source=source):
                self.child("source = " + repr(source) + "\n" + textwrap.dedent(r"""
                    import os
                    from pathlib import Path
                    from opendoors import Door
                    root = Path("node directory " * 10 + "7")
                    root.mkdir(exist_ok=True)
                    p = root / "door.sys"
                    gap = ["0"] * 31
                    for i, text in {0:"COM0:", 2:"8N1", 3:"3", 4:"N", 9:"Long Caller",
                            10:"Home", 11:"555-1212", 12:"555-1213", 13:"unused", 14:"42",
                            17:"2700", 18:"45", 19:"GR", 20:"30", 23:"plain protocol",
                            24:"01-02-24", 25:"17"}.items():
                        gap[i] = text
                    p.write_bytes(("\n".join(gap)+"\n").encode())
                    path = p if source == "file" else root
                    args = ["--silent"]
                    if source == "environment":
                        os.environ["SBBSNODE"] = str(root.absolute())
                    else:
                        os.environ["BBSDEV_DRP"] = "ignored"
                        args += ["--drop", str(path)]
                    with Door.from_args(args) as d:
                        assert d.user.name == "Long Caller", d.user.name
                        if source != "environment":
                            assert str(d.launch_settings.drop_file) == str(path), d.launch_settings
                        from dataclasses import replace
                        d.user = replace(d.user, security=43)
                    assert p.read_bytes().splitlines()[14] == b"43"
                """))

    def test_ini_directory(self):
        self.child(r"""
            from pathlib import Path
            from opendoors import Door
            directory = Path("other.ini")
            directory.mkdir()
            (directory / "door32.sys").write_text("0\n0\n0\nBBS\n17\nCaller\nAlias\n42\n60\n1\n3\n")
            (directory / "DOORDROP.INI").write_text("stale")
            (directory / "BBSDEV.DRP").write_text("stale")
            with Door.from_args(["--silent", "--drop", str(directory)]) as d:
                assert d.user.name == "Caller" and d.system.node == 3
        """)

    def test_dimensions(self):
        from opendoors import LaunchOverrides
        for invalid in (dict(columns=0), dict(rows=65536)):
            with self.assertRaises(ValueError):
                LaunchOverrides(**invalid)
        self.child("""
            from opendoors import Door
            with Door.from_args(["--silent", "--local", "--columns", "132", "--rows", "43"]) as d:
                assert (d.terminal.columns, d.terminal.rows) == (132, 43)
        """)

    def test_graphics_modes(self):
        from opendoors import LaunchOverrides
        with self.assertRaises(TypeError):
            LaunchOverrides(graphics=True)
        for mode, expected in (("off", (False, False, False)),
                               ("ansi", (True, False, False)),
                               ("avatar", (True, True, False)),
                               ("rip", (True, False, True))):
            with self.subTest(mode=mode):
                self.child(f"""
                    from opendoors import Door, Graphics
                    with Door.from_args(["--silent", "--local", "--graphics", "{mode}"],
                                        graphics=Graphics(ansi=False, avatar=True, rip=True)) as d:
                        t = d.terminal
                        assert (t.ansi, t.avatar, t.rip) == {expected}, t
                """)

    def test_graphics_override_replaces_drop_file_mode(self):
        self.child(r"""
            from pathlib import Path
            from opendoors import Door
            p = Path("door32.sys")
            p.write_bytes(b"0\n0\n0\nBBS\n17\nCaller\nAlias\n42\n60\n2\n3\n")
            with Door.from_args(["--drop", str(p), "--silent", "--graphics", "ansi"]) as d:
                assert d.terminal.ansi and not d.terminal.avatar and not d.terminal.rip
        """)
        self.child(r"""
            from pathlib import Path
            from opendoors import Door, GraphicsMode, LaunchOverrides
            p = Path("door32.sys")
            p.write_bytes(b"0\n0\n0\nBBS\n17\nCaller\nAlias\n42\n60\n3\n3\n")
            with Door.from_args(["--drop", str(p), "--silent", "--graphics", "off"],
                                overrides=LaunchOverrides(graphics=GraphicsMode.AVATAR)) as d:
                assert d.terminal.ansi and d.terminal.avatar and not d.terminal.rip
        """)

    def test_launcher_options(self):
        self.child(r"""
            from opendoors import Door, Encoding
            from datetime import timedelta
            with Door.from_args(["--node", "0", "--username", "Grace Hopper",
                    "--bbs-name", "Café BBS", "--location", "New York",
                    "--security", "65535", "--graphics", "off", "--time-left", "20",
                    "--cp437-utf8"]) as d:
                assert d.user.name == "Grace Hopper" and d.user.location == "New York"
                assert d.user.security == 65535 and d.system.name == "Café BBS"
                assert not d.terminal.ansi and d.terminal.encoding == Encoding.UTF8
                assert d.time_remaining == timedelta(minutes=20)
        """)

    def test_numbered_local(self):
        self.child("""
            from opendoors import Connection, Door
            with Door.from_args(["--local", "--node", "4", "--silent"]) as d:
                assert d.connection == Connection.LOCAL and d.system.node == 4
        """)

    def test_local_node_drop(self):
        self.child(r"""
            from pathlib import Path
            from opendoors import Connection, Door
            Path("door32.sys").write_text("0\n0\n0\nBBS\n17\nLocal Caller\nAlias\n42\n60\n1\n3\n")
            with Door.from_args(["--drop", "door32.sys", "--node", "0", "--silent"]) as d:
                assert d.user.name == "Local Caller"
                assert d.system.node == 0 and d.connection == Connection.LOCAL
        """)

        self.child(r"""
            from pathlib import Path
            from opendoors import Connection, Door
            with Door(drop=Path("door32.sys"), node=0, silent=True) as d:
                assert d.user.name == "Local Caller"
                assert d.system.node == 0 and d.connection == Connection.LOCAL
        """)

    def test_node_zero_socket(self):
        self.child(r"""
            from socket import create_server, create_connection
            from opendoors import Connection, Door
            with create_server(("127.0.0.1", 0)) as server, create_connection(server.getsockname()) as peer:
                stream, _ = server.accept()
                peer.settimeout(3)
                with Door.from_args(["--node", "0", "--socket", str(stream.detach())]) as d:
                    assert d.system.node == 1 and d.connection == Connection.CONNECTED
                    assert d.write_raw(b"Z") == 1
                    assert peer.recv(1) == b"Z"
        """)

    @unittest.skipUnless(os.name == "posix", "BBSDEV stdio requires Unix")
    def test_node_zero_stdio(self):
        child = self.child(r"""
            import os
            from pathlib import Path
            from opendoors import Connection, Door
            p = Path("BBSDEV.DRP")
            p.write_text("1.0\nstdio\n\nCaller\nID\n80\n25\nY\nN\n1.332\n\nIBM437\nen-US\nBBS\nHost\nSysop\n42\n0\nN\n")
            os.environ["BBSDEV_DRP"] = str(p.absolute())
            with Door(silent=True) as d:
                assert d.system.node == 0 and d.connection == Connection.LOCAL
                d.print("local stdio")
        """)
        self.assertIn(b"local stdio", child.stdout)

    @unittest.skipUnless(os.name == "posix", "Unix stdio EOF policies")
    def test_stdio_eof_policy(self):
        for policy in ("CONNECTION_DEFAULT", "DISCONNECT"):
            with self.subTest(policy=policy):
                self.child(rf"""
                    from pathlib import Path
                    import opendoors as od
                    path = Path("BBSDEV.DRP")
                    path.write_text("1.0\nstdio\n\nCaller\nID\n80\n25\nY\nN\n1.332\n\nIBM437\nen-US\nBBS\nHost\nSysop\n42\n0\nN\n")
                    policy = od.EofPolicy.{policy}
                    door = od.Door(drop=path, silent=True, eof_policy=policy)
                    try:
                        with door as d:
                            d.poll_input()
                            d.poll()
                    except od.SessionEnded:
                        assert policy == od.EofPolicy.DISCONNECT
                        assert door.exit_info.reason == od.ExitReason.CARRIER_LOST
                    else:
                        assert policy == od.EofPolicy.CONNECTION_DEFAULT
                """)

    def test_legacy_connection(self):
        self.child(r"""
            from pathlib import Path
            from socket import create_server, create_connection
            from opendoors import Door, LaunchOverrides
            with create_server(("127.0.0.1", 0)) as server, create_connection(server.getsockname()) as peer:
                stream, _ = server.accept()
                peer.settimeout(3)
                Path("door32.sys").write_text("2\n0\n38400\nBBS\n17\nFixture Caller\nAlias\n42\n60\n1\n3\n")
                with Door.from_args(["--drop", "door32.sys", "--socket", str(stream.detach()), "--silent",
                                     "--time-left", "7", "--security", "0", "--node", "0"],
                                    overrides=LaunchOverrides(security=18)) as d:
                    assert d.user.security == 18 and d.system.node == 1
                    assert d.time_remaining.total_seconds() == 420
                    assert d.user.name == "Fixture Caller"
                    assert d.telnet_binary is None
                    assert d.write_raw(b"\xffZ") == 2
                    assert peer.makefile("rb").read(2) == b"\xffZ"
        """)

    def test_remote_drop_node_zero(self):
        self.child(r"""
            from pathlib import Path
            from socket import create_server, create_connection
            from opendoors import Connection, Door
            p = Path("door32.sys")
            with create_server(("127.0.0.1", 0)) as server, create_connection(server.getsockname()) as peer:
                stream, _ = server.accept()
                peer.settimeout(3)
                p.write_text(f"2\n{stream.detach()}\n38400\nBBS\n17\nFixture Caller\nAlias\n42\n60\n1\n3\n")
                with Door.from_args(["--node", "0", "--drop", str(p), "--silent"]) as d:
                    assert d.system.node == 1 and d.connection == Connection.CONNECTED
                    assert d.user.name == "Fixture Caller" and d.telnet_binary is not None
                    # The Telnet connection can send negotiation bytes first.
                    d.println("Z")
                    assert peer.makefile("rb").readline().endswith(b"Z\r\n")
            assert p.read_text().splitlines()[10] == "3"
        """)

    def test_geometry(self):
        self.child("""
            from opendoors import Door, SizeSource
            with Door(local=True, silent=True) as d:
                g = d.geometry
                assert d.physical_size is None
                generation = d.screen_generation
                d.print("X")
                assert d.screen_generation[0] != generation[0] and d.screen_generation[1] == generation[1]
                assert (g.columns, g.rows, g.page_length) == (80, 25, 23), g
                assert g.row_source == g.page_source == SizeSource.ASSUMED
        """)

    @unittest.skipUnless(os.name == "posix", "Unix pseudoterminal")
    def test_detect_geometry(self):
        self.child("""
            import os, termios
            from opendoors import Door, SizeSource
            master, slave = os.openpty()
            os.dup2(slave, 1)
            with Door(local=True, silent=True) as d:
                generation = d.screen_generation
                for height in (23, 34):
                    termios.tcsetwinsize(slave, (height, 111))
                    assert d.physical_size == (111, height)
                    assert d.screen_generation[0] != generation[0]
                    generation = d.screen_generation
                    g = d.geometry
                    assert (g.columns, g.rows, g.page_length) == (111, height, 23), g
                    assert g.row_source == g.column_source == SizeSource.DETECTED
                    assert g.page_source == SizeSource.ASSUMED
        """)

    @unittest.skipUnless(os.name == "posix", "Unix pseudoterminal")
    def test_cursor_resize(self):
        self.child("""
            import os, termios
            from opendoors import Door
            master, slave = os.openpty()
            os.dup2(slave, 1)
            termios.tcsetwinsize(slave, (24, 80))
            with Door(local=True, silent=True) as d:
                d.set_cursor(2, 3)
                for height, width in [(30,96), (24,80), (48,160)]:
                    termios.tcsetwinsize(slave, (height, width))
                    assert d.physical_size == (width, height)
                    target = (height - 1, width - 1)
                    termios.tcsetwinsize(slave, (20, 70))
                    assert not d.try_set_cursor(*target)
                    termios.tcsetwinsize(slave, (height, width))
                    assert d.try_set_cursor(*target)
                    assert d.cursor == (height - 1, width - 1), d.cursor
                    try:
                        d.set_cursor(height, width)
                    except ValueError:
                        pass
                    else:
                        raise AssertionError("cursor outside resized window")
        """)

    @unittest.skipUnless(os.name == "posix", "Unix pseudoterminal")
    def test_supplied_physical_size(self):
        self.child("""
            import os, termios
            from opendoors import Door, LaunchOverrides
            master, slave = os.openpty()
            os.dup2(slave, 1)
            termios.tcsetwinsize(slave, (24, 80))
            with Door(local=True, silent=True,
                      overrides=LaunchOverrides(columns=120, rows=40)) as d:
                assert (d.geometry.columns, d.geometry.rows) == (120, 40)
                assert d.physical_size == (80, 24)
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
                assert d.geometry.rows == 33 and d.geometry.row_source.name == "SUPPLIED"
                assert d.user.display_name == "Renée" and d.terminal.fits(100,33)
                assert d.system.node == 7 and d.terminal.rows == 33
            assert p.read_bytes() == data
        """)

    def test_bbsdev_overrides(self):
        self.child(r"""
            from datetime import timedelta
            import os
            from pathlib import Path
            from opendoors import Door, Encoding, GraphicsMode, LaunchOverrides
            p = Path("BBSDEV.DRP")
            data = ("1.0\nlocal\n\nRenée\n🔑:42\n100\n33\nY\nN\n1.332\n"
                    "2099-01-01T00:00:00Z\nIBM437\nen-US\nBBS 1.0\nThe Café\nJörg\n65535\n7\nN\n").encode()
            p.write_bytes(data)
            os.environ["BBSDEV_DRP"] = str(p.absolute())
            with Door.from_args(["--silent", "--username", "André", "--time-left", "10",
                                 "--cp437-utf8", "--node", "9", "--bbs-name", "New BBS",
                                 "--columns", "120", "--rows", "40", "--graphics", "rip"],
                                overrides=LaunchOverrides(time_left=timedelta(minutes=5),
                                                          columns=132, node=8, graphics=GraphicsMode.OFF)) as d:
                assert d.time_remaining == timedelta(minutes=5)
                assert d.user.name == "André" and d.user.id == "🔑:42".encode()
                assert d.system.node == 8 and d.system.name == "New BBS"
                assert (d.terminal.columns, d.terminal.rows) == (132, 40)
                assert d.terminal.encoding == Encoding.UTF8 and not d.terminal.ansi
                assert not d.terminal.avatar and not d.terminal.rip
            assert p.read_bytes() == data
        """)

    def wildcat_primary(self):
        node = self.root / ("node" * 20)
        node.mkdir()
        gap = ["0"] * 52
        for i, text in {0:"COM0:STDIO", 2:"8N1", 3:"3", 4:"N", 9:"Fixture Caller",
                10:"Home", 11:"555-1212", 12:"555-1213", 13:"secret", 14:"42",
                17:"2460", 18:"41", 19:"NG", 20:"30", 23:"plain protocol",
                24:"01-02-24", 25:"17"}.items():
            gap[i] = text
        (node / "door.sys").write_bytes(("\r\n".join(gap) + "\r\n").encode())
        return node

    def test_explicit_plus_seconds(self):
        node = self.wildcat_primary()
        primary = node / "door.sys"
        fields = primary.read_text().splitlines()
        fields[17:19] = ["+309", "5"]
        chain = [
            "00017", "Fixture Alias", "Fixture Caller", "N0CALL", "unused", "M",
            "unused", "01/01/80", "100", "30", "42", "0", "0", "1", "0",
            "   +309.75", "unused", "unused", "unused", "KB", "0 ", "unused",
            "secret", "unused", "unused", "unused", "unused", "unused", "unused",
            "N,8,1",
        ]
        for path, lines, index, expected in (
            (node / "chain.txt", chain, 15, "249.75"),
            (primary, fields, 17, "249"),
            (node / "chain.txt", chain[:15] + ["\t +309.75"] + chain[16:], 15, "249.75"),
            (primary, fields[:17] + ["\t309"] + fields[18:], 17, "249"),
        ):
            for saved in (False, True):
                with self.subTest(file=path.name, saved=saved):
                    path.write_bytes(("\r\n".join(lines) + "\r\n").encode())
                    self.child(f"name = {path.name!r}\nsaved = {saved}\n" + textwrap.dedent(r"""
                        from datetime import timedelta
                        from pathlib import Path
                        from opendoors import Door, DropRecord
                        path = Path("node" * 20) / name
                        opts = {"record": DropRecord.detect(path)} if saved else {"drop": path}
                        with Door(silent=True, **opts) as d:
                            assert d.time_remaining == timedelta(minutes=5)
                            d.time_remaining = timedelta(minutes=4)
                        assert d.writeback_info.code == 0
                    """))
                    self.assertEqual(path.read_text().splitlines()[index].strip(), expected)

    def test_companion_preflight(self):
        node = self.wildcat_primary()
        first = node / "USERINFO.DAT"
        first.write_bytes(b"Other Caller\nLOCAL\n8\nY\nY\n\n\n5\nN\n1\n0\nGUEST\n0\n1\nAlias\nN\n0\n0\n")
        self.child(r"""
            import errno
            from pathlib import Path
            from opendoors import Door, DropRecord, DropFileError, DropIssue
            node = Path("node" * 20)
            path = node / "door.sys"
            record = DropRecord.detect(path)
            other = node / "userinfo.dat"
            for duplicate in (False, True):
                if duplicate:
                    if other.exists():
                        break
                    other.write_bytes((node / "USERINFO.DAT").read_bytes())
                for opts in ({"drop": path}, {"record": record}):
                    try:
                        with Door(silent=True, **opts):
                            raise AssertionError("accepted conflicting companion")
                    except DropFileError as e:
                        assert Path(e.path).name.lower() == "userinfo.dat", e
                        if duplicate:
                            assert e.kind == DropIssue.AMBIGUOUS and e.errno == errno.EEXIST
                        else:
                            assert e.kind == DropIssue.INVALID
            with Door(silent=True, record=record, wildcat_companions=False) as d:
                assert d.user.name == "Fixture Caller"
        """)

    def test_writeback_target(self):
        node = self.wildcat_primary()
        primary = node / "door.sys"
        original = primary.read_bytes()
        companion = node / "SYSINFO.DAT"
        initial = b"Station\nLOCAL\n8\nR\nN\n27\n" + b"0\n"*13
        for stale in (False, True):
            companion.write_bytes(initial)
            self.child(f"stale = {stale}\n" + textwrap.dedent(r"""
                import errno
                from datetime import timedelta
                from pathlib import Path
                from opendoors import Door, NativeError, WritebackIssue
                node = Path("node" * 20)
                companion = node / "SYSINFO.DAT"
                try:
                    with Door(silent=True, drop=node / "door.sys") as d:
                        d.time_remaining = timedelta(minutes=26)
                        if stale:
                            companion.write_bytes(b"new host record")
                        else:
                            (node / "SYSINFO.DAT.od-new").write_bytes(b"busy")
                except NativeError:
                    info = d.writeback_info
                    assert info.path == companion and info.code != 0, info
                    assert info.issue == (WritebackIssue.STALE if stale else WritebackIssue.IO), info
                    if not stale:
                        assert info.system_error == errno.EEXIST, info
                else:
                    raise AssertionError("missing writeback failure")
            """))
            self.assertEqual(primary.read_bytes(), original)
            self.assertEqual(companion.read_bytes(), b"new host record" if stale else initial)
            if not stale:
                blocker = node / "SYSINFO.DAT.od-new"
                self.assertEqual(blocker.read_bytes(), b"busy")
                blocker.unlink()

    def test_stale_saved_primary_with_companion(self):
        node = self.wildcat_primary()
        primary = node / "door.sys"
        original = primary.read_bytes()
        companion = node / "SYSINFO.DAT"
        initial = b"Station\nLOCAL\n8\nR\nN\n27\n" + b"0\n"*13
        companion.write_bytes(initial)
        for missing in (True, False):
            primary.write_bytes(original)
            self.child(f"missing = {missing}\n" + textwrap.dedent(r"""
                from datetime import timedelta
                from pathlib import Path
                from opendoors import Door, DropRecord, NativeError
                primary = Path("node" * 20) / "door.sys"
                saved = DropRecord.detect(primary)
                if missing:
                    primary.unlink()
                else:
                    primary.write_bytes(b"another caller")
                try:
                    with Door(silent=True, record=saved) as d:
                        d.time_remaining = timedelta(minutes=26)
                except NativeError as e:
                    assert e.operation == "shutdown"
                    assert d.writeback_info.code != 0
                    import errno
                    from opendoors import WritebackIssue
                    info = d.writeback_info
                    assert info.issue == WritebackIssue.STALE, info
                    assert info.path == primary and info.code != 0
                    assert info.system_error == (errno.ENOENT if missing else None), info
                else:
                    raise AssertionError("silent accounting failure")
            """))
            self.assertEqual(companion.read_bytes(), initial)
            if not missing:
                self.assertEqual(primary.read_bytes(), b"another caller")

    def test_host_update_refuses_changed_caller(self):
        node = self.wildcat_primary()
        primary = node / "door.sys"
        initial = primary.read_bytes()
        for fmt in ("gap", "wildcat"):
            for saved in (False, True):
                with self.subTest(fmt=fmt, saved=saved):
                    primary.write_bytes(initial)
                    self.child(f"saved = {saved}\nlayout = {fmt!r}\n" + textwrap.dedent(r"""
                        from dataclasses import replace
                        from pathlib import Path
                        from opendoors import Door, DropRecord, NativeError
                        path = Path("node" * 20) / "door.sys"
                        fields = path.read_bytes().splitlines()
                        fields[25] = b"9223372036854775850"
                        original = b"\r\n".join(fields[:31 if layout == "gap" else 52]) + b"\r\n"
                        path.write_bytes(original)
                        options = {"record": DropRecord.detect(path)} if saved else {"drop": path}
                        try:
                            with Door(silent=True, **options) as door:
                                assert door.launch_info.source_number == "9223372036854775850"
                                assert door.user.number == 42
                                door.user = replace(door.user, security=43)
                                changed = original.replace(fields[25], b"2")
                                path.write_bytes(changed)
                        except NativeError as error:
                            assert error.operation == "shutdown"
                        else:
                            raise AssertionError("expected a stale return error")
                        assert path.read_bytes() == changed
                    """))

    def test_sysinfo_remote(self):
        node = self.wildcat_primary()
        userinfo = node / "USERINFO.DAT"
        old = b"Old Caller\nLOCAL\n8\nY\nY\n\n\n5\nN\n1\n0\nGUEST\n0\n1\nAlias\nN\n0\n0\n"
        userinfo.write_bytes(old)
        self.child(r"""
            from datetime import timedelta
            from pathlib import Path
            import socket
            from opendoors import Door
            node = Path("node" * 20)
            primary = node / "door.sys"
            original = primary.read_bytes()
            decoy = Path("SYSINFO.DAT")
            decoy.write_bytes(b"Wrong directory\r\n")
            companion = node / decoy
            companion.write_bytes(b"My Station\r\n019200\r\n03\r\nYes\r\ny\r\n027\r\n0014\r\n08\r\n 9 \r\n010\r\n"
                                  b"0091\r\n65535\r\n-2\r\nY\r\n015\r\n016\r\n017\r\n018\r\n019\r\n020\r\n")
            initial = companion.read_bytes()
            stream, peer = socket.socketpair()
            with peer, Door.from_args(["--silent", "--drop", str(primary), "--socket", str(stream.detach()),
                                       "--time-left", "20", "--bbs-name", "Temporary", "--graphics", "off"]) as d:
                assert d.user.name == "Fixture Caller" and d.user.location == "Home"
                assert d.user.security == 42 and d.system.node == 3 and not d.drop_file_info.extended
                assert d.system.name == "Temporary" and not d.terminal.ansi
                assert d.user.message_area == 91 and not d.user.error_free
                assert d.time_remaining == timedelta(minutes=20)
            assert companion.read_bytes() == initial
            assert primary.read_bytes() == original
            assert decoy.read_bytes() == b"Wrong directory\r\n"
            assert not (node / "SYSINFO.NEW").exists()
        """)
        self.assertEqual(userinfo.read_bytes(), old)

    def test_sysinfo_partial_and_missing(self):
        node = self.wildcat_primary()
        for case in ("invalid", "short", "missing"):
            with self.subTest(case=case):
                record = b"Station\nLOCAL\n\nY\nY\n27\n" + b"0\n"*11
                if case == "invalid":
                    record = record.replace(b"\nY\n", b"\ny\n", 1) + b"0\n"
                companion = node / "SYSINFO.DAT"
                fallback = node / "USERINFO.DAT"
                if case == "missing":
                    (self.root / "SYSINFO.DAT").write_bytes(record)
                else:
                    companion.write_bytes(record)
                    fallback.write_bytes(b"Other Caller\n")
                result = self.child(r"""
                    from datetime import timedelta
                    from pathlib import Path
                    from opendoors import Door
                    p = Path("node" * 20) / "door.sys"
                    with Door.from_args(["--silent", "--drop", str(p)]) as d:
                        assert d.user.name == "Fixture Caller"
                        assert d.system.name != "Station"
                        assert d.time_remaining == timedelta(minutes=41)
                """, status=0 if case == "missing" else 1)
                self.assertEqual(b"DropFileError: Wildcat companion" in result.stderr,
                                 case != "missing")
                if case == "missing":
                    self.assertFalse(companion.exists())
                else:
                    self.assertEqual(companion.read_bytes(), record)
                    self.assertEqual(fallback.read_bytes(), b"Other Caller\n")
                    companion.unlink()
                    fallback.unlink()
                self.assertFalse((node / "SYSINFO.NEW").exists())

    def test_userinfo_overrides(self):
        node = self.wildcat_primary()
        primary = (node / "door.sys").read_bytes()
        companion = node / "userinfo.dat"
        fields = [b"Fixture Caller", b"LOCAL", b"8", b"Y", b"Y", b"14:22 02/22/91",
                  b"14:28 02/22/91", b"27", b"N", b"11", b"2", b"NEWUSER",
                  b"60", b"1", b"Alias", b"N", b"15", b"70000"]
        companion.write_bytes(b"\n".join(fields) + b"\n")
        self.child(r"""
            from datetime import timedelta
            from pathlib import Path
            from opendoors import Door
            node = Path("node" * 20)
            with Door.from_args(["--silent", "--drop", str(node / "door.sys"),
                                 "--username", "Temporary", "--time-left", "15",
                                 "--graphics", "off"]) as d:
                assert d.user.name == "Temporary" and d.user.alias == "Alias"
                assert d.user.security == 42 and d.user.location == "Home"
                assert d.user.downloads == 15 and d.user.download_kb == 70000
                assert d.time_remaining == timedelta(minutes=15) and not d.terminal.ansi
                d.hangup()
        """)
        fields[15] = b"Y"
        self.assertEqual(companion.read_bytes(), b"\n".join(fields) + b"\n")
        self.assertEqual((node / "door.sys").read_bytes(), primary)
        self.assertFalse((node / "USERINFO.NEW").exists())
        self.assertFalse((node / "SYSINFO.DAT").exists())

    def test_wildcat_requires_door_sys(self):
        record = b"Station\nLOCAL\n8\nR\nN\n27\n" + b"0\n"*13
        for name in ("SYSINFO.DAT", "USERINFO.DAT"):
            (self.root / name).write_bytes(record)
        self.child(r"""
            from datetime import timedelta
            from pathlib import Path
            from opendoors import Door
            p = Path("dorinfo1.def")
            p.write_bytes(b"Primary\nTest\nSysop\nCOM0\n38400\n8N1\nFixture\nCaller\nHome\n1\n42\n41\n")
            with Door.from_args(["--silent", "--drop", str(p)]) as d:
                assert d.system.name == "Primary" and d.user.name == "Fixture Caller"
                assert not d.terminal.rip and d.time_remaining == timedelta(minutes=41)
        """)
        for name in ("SYSINFO.DAT", "USERINFO.DAT"):
            self.assertEqual((self.root / name).read_bytes(), record)

    def test_override_writeback(self):
        self.child(r"""
            from dataclasses import replace
            from datetime import timedelta
            import os
            from pathlib import Path
            from opendoors import Door
            gap = ["0"] * 31
            for i, text in {0:"COM0:STDIO", 2:"8N1", 3:"3", 4:"N", 9:"Fixture Caller",
                    10:"Home", 11:"555-1212", 12:"555-1213", 13:"unused", 14:"42",
                    17:"2700", 18:"45", 19:"GR", 20:"30", 23:"plain protocol",
                    24:"01-02-24", 25:"17"}.items():
                gap[i] = text
            p = Path("door.sys")
            p.write_bytes(("\n".join(gap)+"\n").encode())
            import socket
            stream, peer = socket.socketpair()
            os.environ.update(BBSDEV_DRP="invalid", TASK="2")
            with peer, Door.from_args(["--silent", "--drop", str(p), "--node", "9",
                                 "--socket", str(stream.detach()),
                                 "--time-left", "20", "--security", "0",
                                 "--rows", "43", "--graphics", "rip",
                                 "--username", "Temporary", "--location", "Away"]) as d:
                assert d.terminal.ansi and d.terminal.rip and not d.terminal.avatar
                assert d.terminal.rows == 43
                assert d.cell(42, 79).character == " "
                assert d.user.security == 0 and d.system.node == 9
                assert d.user.name == "Temporary" and d.user.location == "Away"
                assert d.time_remaining == timedelta(minutes=20)
                d.time_remaining = timedelta(minutes=15)
                d.user = replace(d.user, location="Moved")
            result = p.read_bytes().decode("cp437").splitlines()
            assert result[9:11] == [gap[9], "Moved"], result
            assert result[14] == "42" and result[18] == "40", result
            assert result[19:21] == ["GR", "30"], result
            assert result[0] == gap[0] and result[3] == "3", result
        """)

    def test_modern_connection(self):
        self.child(r"""
            from datetime import timedelta
            import os
            from pathlib import Path
            from socket import create_server, create_connection
            from opendoors import Door, LaunchOverrides, Encoding
            p = Path("Node.ini")
            data = ("[file]\nFILE_TIME=2026-10-31T12:00:00\nFILE_UTF8=1\n"
                    "[system]\nSYS_SOFTWARE=Host\nSYS_NAME=Café\nSYS_OP=Jörg\nSYS_NODE_NUM=3\n"
                    "[session]\nTIME_LEFT=115\n[comm]\nCOMM_TYPE=local\n[user]\nUSER_REALNAME=Renée\nUSER_ALIAS=猫\n"
                    "USER_KEY=Case-42\n[terminal]\nTERM_TYPE=ansi\n[x-sbbs]\nX_SBBS_LEVEL=42\n").encode()
            p.write_bytes(data)
            os.environ["DOORDROP_INI"] = str(p.absolute())
            with create_server(("127.0.0.1", 0)) as server, create_connection(server.getsockname()) as peer:
                stream, _ = server.accept()
                peer.settimeout(3)
                with stream, Door.from_args(["--silent", "--username", "André", "--node", "6",
                        "--security", "1", "--graphics", "off", "--socket", "999",
                        "--time-left", "30", "--cp437-utf8"], overrides=LaunchOverrides(socket=stream, security=0)) as d:
                    assert d.time_remaining == timedelta(minutes=2)
                    assert d.user.name == "André" and d.user.alias == "猫"
                    assert d.user.security == 0 and d.system.node == 6
                    assert not d.terminal.ansi and d.terminal.encoding == Encoding.UTF8
                    assert d.write_raw(b"\xffZ") == 2
                    assert peer.makefile("rb").read(2) == b"\xffZ"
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
                assert d.poll_input() is None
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
            from opendoors import Door, Color
            with Door(local=True,silent=True) as d:
                assert d.read_line(2) == "ab"
                assert d.answer("YN") == "Y"
                assert d.read_line(1) == "a"
                assert d.read_line_with(1) == "b"
                assert d.read_cp437(1) == b"c"
                assert d.read_line(1) == "d"
                assert d.read_char(mask=b"*") == "x"
                assert d.answer("PQ", default="Q") == "Q"
                from opendoors import InvalidInput
                assert issubclass(InvalidInput, ValueError)
                try:
                    d.read_int(5,20)
                except InvalidInput:
                    pass
                else:
                    raise AssertionError("accepted truncated number")
                assert d.read_int(0,20,default=0) == 0
                assert d.pause(newline=False, fg=Color.RED) == "x"
                assert d.select(["a", "b"]) == 1
                from opendoors import ChoicePage
                assert d.select_page(["a"], ChoicePage(total=1)) == (0, True)
                # Fetch one extra label to establish a lower bound on each page.
                rows = list("abcde")
                first = 0
                for expected in [(2, False), (4, False), (2, False), (4, False), (4, True)]:
                    labels = rows[first:first + 3]
                    page = ChoicePage(first=first, size=2, total=first + len(labels))
                    assert d.select_page(labels[:2], page) == expected
                    first = expected[0]
        """)], input=b"ac\x08bd\rya\r\nb\r\nc\r\nd\r\nx\r0200\r\n\r\nx21nnpn1", capture_output=True,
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
            for args in (['-n','+2'], ['--time','1_2'], ['-l','-d',''],
                         ['--columns','0'], ['--rows','0'], ['--columns','65536'], ['--rows','65536'],
                         ['--time-left','32768'], ['--graphics','bad'],
                         ['--graphics','on'], ['--graphics','0'], ['--graphics','1'],
                         ['--graphics','ascii'], ['--graphics','ANSI'], ['--security','65536'],
                         ['--socket','0'], ['--handle','-1'], ['--username',''],
                         ['--local','--socket','5'], ['--socket','5','--handle','6']):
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

    def test_profiles(self):
        self.child("""
            from dataclasses import replace
            from opendoors import *
            with Door(local=True, silent=True) as d:
                old = d.user
                assert len(old.menu_stack) == 50 and len(old.flags) == 4
                d.user = replace(old, name="René", login_security=-12,
                                    login_password=Secret(b"hidden"), net_credit=2**32-1,
                                    account_credit=4_000_000_000, screen_width=400)
                assert (d.user.net_credit, d.user.account_credit, d.user.screen_width) == (2**32-1, 4_000_000_000, 400)
                assert d.user.name == "René" and d.user.login_security == -12
                assert d.user.login_password.expose() == b"hidden"
                assert "hidden" not in repr(d.user)
                d.system = replace(d.system, calls=123)
                assert d.system.calls == 123 and len(d.system.busy_per_hour) == 24
                assert not d.drop_file_info.extended
                for op in [lambda: setattr(d,"system",replace(d.system, node=55)),
                           lambda: setattr(d,"user",replace(d.user, name_bytes=b"?")),
                           lambda: setattr(d,"user",replace(d.user, security=True)),
                           lambda: setattr(d,"user",replace(d.user, flags=b"x"))]:
                    try:
                        op()
                    except (ValueError, TypeError):
                        continue
                    assert False
                assert d.user.name == "René"
                d.eight_bit = True
                d.ansi = True
                d.avatar = True
                d.rip = True
                d.encoding = Encoding.CP437
                t = d.terminal
                assert t.eight_bit and t.ansi and t.avatar and t.rip
                assert isinstance(t.rip_version, int)
                assert t.encoding.decode_bytes(t.encoding.encode_text("é")) == "é"
                assert isinstance(d.local_display_is_tty, bool)
                assert d.line_settings.baud == 0
                d.carrier_detection = False
                try:
                    d.set_dtr(False)
                except Unsupported:
                    pass
        """)

    def test_settings(self):
        self.child("""
            from dataclasses import replace
            from datetime import timedelta as td
            from pathlib import Path
            import os
            from opendoors import *
            assert HEADER_VERSION[:2] == (6, 6)
            Path("game.cfg").write_text("Title Test BBS\\nExtra value\\n")
            lines = []
            options = dict(config_file="game.cfg", copyright="2026",
                config_keywords={ConfigKeyword.SYSTEM_NAME:"Title"},
                custom_lines={CustomLine.USER_NAME:"caller"},
                on_config_line=lambda *a: lines.append(a),
                input_capacity=512, serial=SerialOptions(irq=4),
                graphics=Graphics(ansi=True), deferred_log_file="later.log",
                session_policy=SessionPolicy(clear_on_exit=False))
            with Door.from_args(["--local","--silent"], **options) as d:
                assert d.program_info.copyright == "2026"
                assert d.config_file == Path("game.cfg")
                assert d.config_keyword(ConfigKeyword.SYSTEM_NAME) == "TITLE"
                assert d.custom_line(CustomLine.USER_NAME) == "CALLER"
                assert ("EXTRA", "value") in lines
                assert d.system.name == "Test BBS"
                assert d.launch_settings.silent
                d.legacy = replace(d.legacy, max_key_latency=td(milliseconds=20))
                assert d.legacy.max_key_latency == td(milliseconds=20)
                assert d.input_capacity == 512
                d.session_policy = replace(d.session_policy, caller_keyboard=False)
                assert not d.session_policy.caller_keyboard
                d.exit_policy = ExitPolicy(ExitLevels(1,2,3,4,5,6,7))
                assert d.exit_policy.levels.normal == 7
                d.set_feature_enabled(Feature.OPERATOR_KEYS, False)
                assert not d.feature_enabled(Feature.OPERATOR_KEYS)
                assert d.communications.serial.irq == 4
                d.set_disable_dtr_command("AT|")
                assert d.communications.disable_dtr_command == "AT|"
                assert d.withheld_time == td()
                assert d.last_diagnostic == d.take_diagnostic()
                assert not Path("later.log").exists()
                d.open_log()
                d.logging_enabled = True
                assert d.logging_enabled
                d.log("checked")
                assert "checked" in Path("later.log").read_text()
                if os.name == "nt":
                    assert isinstance(d.window_options, WindowOptions)
                else:
                    try: d.window_options
                    except Unsupported: pass
                    else: assert False
                d.shutdown(code=3)
        """)

    def test_native_options(self):
        self.child("""
            from opendoors import *
            seen = []
            opts = dict(native_args=["/LOCAL","-N","5","-flag","-theme","Blue","Sky"],
                on_native_flag=lambda k:k=="-flag", on_native_option=lambda *a:seen.append(a))
            with Door(silent=True, **opts) as d:
                assert seen == [("-theme", "Blue Sky")]
                assert d.system.node == 5
        """)
        self.child("""
            from opendoors import *
            with Door(silent=True, native_byte_args=[b"/LOCAL"]) as d:
                d.exit_process(17)
        """, 17)

    def test_operator(self):
        self.child("""
            from dataclasses import replace
            import os
            from opendoors import *
            seen = []
            def cancel():
                seen.append("start")
                return ChatDecision.CANCEL
            hooks = dict(before_chat=cancel, after_chat=lambda:seen.append("end"),
                          before_exit=lambda:seen.append("exit"))
            with Door(local=True, silent=True, **hooks) as d:
                control = d.chat_control
                d.chat()
                d.check_callbacks()
                assert not control.is_active() and not d.chat_active
                d.operator_keys = replace(d.operator_keys, chat=OperatorKey(65))
                assert d.operator_keys.chat.scan == 65
                key = OperatorKey(147)
                d.bind_key(key, lambda:None)
                assert key in d.hotkeys and d.last_hotkey is None
                assert d.unbind_key(key) and not d.unbind_key(key)
                for op in (lambda:d.set_personality(Personality.STANDARD),
                           lambda:setattr(d,"status_line",StatusLine.NORMAL),
                           d.request_status_redraw, d.force_status_update,
                           lambda:d.status_line, lambda:d.status_redraw_pending):
                    try: op()
                    except Unsupported: assert os.name != "nt" or not PersonalityContext.has_console_helpers()
            assert seen == ["start","end","exit"]
            control.end()
            assert not control.is_active()
        """)
        self.child("""
            from opendoors import *
            def bad():
                raise LookupError("chat")
            with Door(local=True, silent=True, before_chat=bad) as d:
                d.chat()
                try: d.check_callbacks()
                except LookupError as exc: assert str(exc) == "chat"
                else: assert False
                d.check_callbacks()
        """)

    def test_display(self):
        self.child("""
            from opendoors import *
            from pathlib import Path
            from dataclasses import replace
            opts = dict(color_names={ColorWord.RED:"rouge"}, prompts={Prompt.PRESS_KEY:"go"})
            with Door(local=True, silent=True, **opts) as d:
                d.ansi = True
                assert d.supports_color and d.supports_cursor
                assert d.page_chunk(Pager(1, 1), b"held") == 0
                d.finish_page(Pager(1, 1))
                with Canvas(1, 1) as c:
                    c.put(0, 0, Glyph("A"))
                    try:
                        d.canvas_capabilities(c, Destination.LOCAL)
                    except Unsupported:
                        pass
                    else:
                        raise AssertionError("silent console reported available")
                    try:
                        d.present(c, Destination.LOCAL)
                    except DoorError:
                        pass
                    else:
                        raise AssertionError("silent session exposed local frame")
                d.print_batch([])
                try:
                    d.print_batch([("x", 2), ("!", 256)])
                except ValueError:
                    pass
                else:
                    raise AssertionError("invalid attribute")
                d.set_attribute(14)
                d.println("%", fg=Color.RED)
                d.print("!")
                assert d.cell(0, 0).attribute == 4 and d.cell(1, 0).attribute == 14
                d.clear_screen()
                assert d.prompt(Prompt.PRESS_KEY) == "go"
                d.set_prompt(Prompt.day(0), "Sun")
                assert d.prompt(Prompt.day(0)) == "Sun"
                d.suppress_prompt(Prompt.AFTER_CHAT)
                assert d.prompt(Prompt.AFTER_CHAT) is None
                d.page_keys = PageKeys("Y","N","C")
                assert d.page_keys.nonstop == "C"
                d.display_style = replace(d.display_style, menu_title=42)
                assert d.display_style.menu_title == 42
                assert d.color_name(ColorWord.RED) == "ROUGE"
                assert d.parse_color("bright rouge on blue flashing") == 156
                d.color_markup = ColorMarkup("~")
                d.clear_screen()
                d.print_colored("~rouge~X")
                assert d.attribute == 4
                d.repeat("Y", 2)
                d.write_colored(b"Z")
                area = Rect(0,0,3,0)
                cells = d.read_cells(area)
                assert "".join(c.character for c in cells) == "XYYZ"
                d.write_cells(area, cells[::-1])
                assert d.cell(0,0) == cells[-1]
                assert d.screen_snapshot_size > 0
                d.scroll(Rect(0,0,5,3), -1, overwrite=True)
                try:
                    screen = d.save_local_screen()
                    d.restore_local_screen(screen)
                except Unsupported: pass
                area = Rect(1,1,16,8)
                before = d.read_cells(area)
                def inside():
                    assert d.read_cells(area) != before
                    try: d.close()
                    except OwnershipError: pass
                    else: assert False
                    raise LookupError
                try:
                    with d.window(area, "Test"):
                        inside()
                except LookupError: pass
                else: assert False
                assert d.read_cells(area) == before
                d.file_display = replace(d.file_display, page_pausing=False)
                Path("screens.ans").write_bytes(b"@#ONE\\r\\nOnly\\r\\n")
                d.send_file_section("screens","ONE")
                try: d.send_file_section("screens","none")
                except SectionNotFound: pass
                else: assert False
                Path("FILES.BBS").write_bytes(b" TITLE\\r\\n")
                d.list_files("")
                try:
                    with d.bitmap(0,1,2): pass
                except (ValueError, Unsupported): pass
                else: assert False
        """)

    def test_programs(self):
        self.child("""
            import os, sys
            from pathlib import Path
            from datetime import timedelta as td
            from opendoors import *
            args = split_command_line(b"-a b")
            with Door(local=True, silent=True, registry="reg") as d:
                assert d.split_command_line(b"-a b") == args and args[1:] == [b"-a", b"b"]
                d.spawn_freeze_time = True
                assert d.spawn_freeze_time
                assert d.run_program(sys.executable, ["-c","raise SystemExit(23)"]) == 23
                d.launch_program(sys.executable, ["-c","open('done','w').close()"])
                for i in range(100):
                    if Path("done").exists(): break
                    d.sleep(td(milliseconds=20))
                assert Path("done").exists()
                if os.name != "nt": d.run_command("echo ok > result")
                saved = []
                def work(ticket):
                    saved.append(ticket)
                    assert ticket.poll() is True
                    assert ticket.wait_until(d.elapsed) is True
                    ticket.wait(td(seconds=1))
                    d.poll()
                    return 23
                with d.request_reservation("scores") as ticket:
                    assert work(ticket) == 23
                with d.reservation("scores"):
                    d.poll()
                try: saved[0].poll()
                except OwnershipError: pass
                else: assert False
                old = d.set_unsolicited_output(False)
                d.set_unsolicited_output(old)
        """)

    def test_socket(self):
        self.child(r"""
            from opendoors import *
            from datetime import timedelta as td
            import socket
            with socket.socket() as listener:
                listener.bind(("127.0.0.1",0))
                listener.listen()
                peer = socket.create_connection(listener.getsockname())
                stream, _ = listener.accept()
            with Door(silent=True, socket=stream) as d:
                assert d.communications.uses_socket
                d.encoding = Encoding.UTF8
                peer.sendall(b"\xc3")
                assert d.read_event(td(milliseconds=50)) is None
                assert not d.key_pending()
                peer.sendall(b"\xa9")
                assert d.read_key(td(seconds=1)).char == "é"
                peer.sendall(b"\xc3")
                assert d.read_event(td(milliseconds=50)) is None
                assert d.read_byte_event(InputMode.RAW, td()).key == 0xc3
                peer.sendall(b"\xa9\xff" + "🔑é\x05\x05é�".encode())
                end = d.elapsed + td(seconds=1)
                assert d.read_byte_event(InputMode.CP437, until=end).key == 0x82
                assert d.read_byte_event(InputMode.CP437_RAW_CONTROL, until=end).key == 5
                assert d.read_byte_event(InputMode.CP437, until=end).key.kind == KeyKind.UP
                assert d.read_byte_event(until=end).key == 0xc3
                assert d.read_byte_event(until=end).key == 0xa9
                assert d.read_key().char == "�"
                peer.sendall(b"\xf0\x9f")
                assert d.read_byte_event(InputMode.CP437, td(milliseconds=50)) is None
                assert d.read_byte_event(InputMode.RAW, until=td()) is None
                peer.sendall(b"\x94\x91")
                assert d.read_key(td(seconds=1)).char == "🔑"
                assert d.read_event_until(td()) is None
                assert d.read_byte_event(timeout=td()) is None
                assert d.poll_key_byte() is None
                for choices in (b"", b"\n", b"\n\n"):
                    try: d.answer_byte(choices)
                    except ValueError: pass
                    else: assert False
                peer.sendall(b"Z\0AB\r\nnX1Q2\r")
                assert d.read_byte(td(seconds=1)) == 90
                e = d.read_byte_event(InputMode.RAW, until=d.elapsed+td(seconds=1))
                assert e.key == 0 and e.source == InputSource.REMOTE
                assert d.read_key_byte() == 65 and d.last_key_source == InputSource.REMOTE
                assert d.read_key_byte() == 66 and d.answer_byte(b"\r") == 13
                assert d.answer_byte(b"\nYN") == 78
                assert d.read_line_bytes(4, 48, 57) == b"12"
                assert d.hotkey_menu("absent", b"Y") is MenuResult.MISSING
                d.ansi = True
                peer.sendall(b"7\r")
                assert d.edit_field("#").bytes == b"7"
                peer.sendall("αé\r".encode())
                assert d.edit_field("U", options=FieldOptions(cp437=True)).bytes == b"\x90"
                peer.sendall(b"a!\r")
                assert d.edit_field("U#", options=FieldOptions(unrestricted=True)).bytes == b"a!"
                peer.sendall("éα\x1a".encode())
                assert d.edit_multiline(options=MultilineOptions(cp437=True)).bytes.startswith(b"\x82\xe0")
                peer.sendall(b"hi\x1a")
                def menu(data):
                    d.poll()
                    assert data.startswith(b"hi")
                    return MenuAction.EXIT
                assert d.edit_multiline(b"", MultilineOptions(area=Rect(1,1,29,6)),menu).bytes.startswith(b"hi")
                m = PopupMenu(2,4,["^Open","E^xit"])
                peer.sendall(b"xo")
                assert d.popup_menu(m) == 1
                with d.popup(m) as popup:
                    assert popup.choose() == 0
            stream.close()
            peer.close()
        """)

    @unittest.skipIf(os.name == "nt", "Unix character locales")
    def test_locale(self):
        for locale, expected in [("C", "cp437"), ("en_US.UTF-8", "utf-8")]:
            self.child(f"""
                import os
                from opendoors import Door
                os.environ["LC_ALL"] = {locale!r}
                with Door(local=True, silent=True) as d:
                    assert d.encoding == {expected!r}
            """)

    def test_codec(self):
        self.child("""
            from opendoors import Encoding
            from opendoors import fit_text
            import unicodedata
            for byte in range(128, 256):
                ch = bytes([byte]).decode("cp437")
                assert fit_text(unicodedata.normalize("NFD", ch), 1) == ch
            assert fit_text("李明", 1, replacement="?") == "?"
            assert fit_text(" é🔑\\0Z", 2) == "éZ"
            assert Encoding.CP437.encode() == b"cp437"
            assert Encoding.CP437.encode_text("é") == bytes([130])
            assert Encoding.UTF8.decode_bytes(b"abc") == "abc"
            assert Encoding.CP437.encode_text("é🔑\\0!", replacement=b"*") == b"\\x82*\\0!"
            assert Encoding.CP437.encode_text("é🔑\\0!", replacement=b"") == b"\\x82\\0!"
            try: Encoding.CP437.encode_text("x", replacement=b"??")
            except ValueError: pass
            else: assert False
        """)

    def test_startup_callbacks(self):
        self.child("""
            from opendoors import *
            def login():
                return CustomLogin("René", "City", 42, 17)
            with Door(silent=True, drop="absent", missing_file=login) as d:
                assert d.user.name == "René" and d.user.security == 42
        """)
        self.child("""
            from opendoors import *
            def fail():
                raise LookupError("shutdown")
            try:
                with Door(local=True, silent=True, before_exit=fail):
                    raise KeyError
            except BaseExceptionGroup as group:
                assert [type(e) for e in group.exceptions] == [KeyError, LookupError]
            else: assert False
        """)
        self.child("""
            from opendoors import *
            attempts = []
            def kernel():
                if attempts:
                    d.poll()
            with Door(local=True, silent=True, kernel=kernel) as d:
                attempts.append(True)
                d.poll()
                attempts.clear()
                try: d.check_callbacks()
                except OwnershipError: pass
                else: assert False
        """)

    def test_resources(self):
        self.child("""
            from opendoors import *
            with Door(local=True, silent=True, registry="local.reg") as d:
                assert d.autodetect().ansi
                with d.request_reservation("first") as ticket:
                    assert ticket.wait()
                    for op in (lambda:d.with_reservation("another", lambda:None),
                               d.request_reservation("another").__enter__):
                        try: op()
                        except OwnershipError: pass
                        else: assert False
                    assert ticket.poll()
                with d.suppress_unsolicited_output():
                    with d.window(Rect(1,1,20,8)):
                        d.print("test")
                with d.reservation("first"):
                    d.poll()
        """)

    def test_prompt_namespaces(self):
        self.child("""
            from opendoors import *
            log = Prompt.log(LogMessage.BEFORE_CHAT)
            prompts = {Prompt.BEFORE_CHAT: "Talk", log: "In chat"}
            with Door(local=True, silent=True, prompts=prompts) as d:
                assert d.prompt(Prompt.BEFORE_CHAT) == "Talk"
                assert d.prompt(log) == "In chat"
        """)

    def test_custom_endpoints(self):
        if os.name != "nt":
            self.child("""
                import socket
                from opendoors import *
                left, right = socket.socketpair()
                with left.makefile("rwb", buffering=0) as device:
                    with Door(silent=True, serial_handle=device) as d:
                        right.sendall(b"A")
                        assert d.read_key_byte() == 65
                        assert d.write_raw(b"B") == 1
                        assert right.recv(1) == b"B"
                    assert device.fileno() >= 0
                left.close()
                right.close()
            """)
        self.child("""
            from opendoors import *
            for args in [dict(serial=SerialOptions(irq=15)),
                         dict(input_capacity=True), dict(socket=True),
                         dict(port=256), dict(when_entering=True),
                         dict(config_keywords={ConfigKeyword.NODE:"too long"}),
                         dict(native_args=[], native_byte_args=[])]:
                try:
                    with Door(silent=True, **args):
                        assert False
                except (TypeError, ValueError, OverflowError):
                    continue
                assert False
        """)

    def test_shutdown_failures(self):
        self.child(r"""
            from pathlib import Path
            from opendoors import Door, NativeError
            def fail():
                raise LookupError("exit hook")
            fields = ["0"] * 31
            for i, value in {0:"COM0:STDIO", 2:"8N1", 3:"3", 4:"N", 9:"Caller",
                             14:"42", 18:"60", 19:"GR", 20:"30", 25:"17"}.items():
                fields[i] = value
            path = Path("door.sys")
            path.write_bytes(("\n".join(fields)+"\n").encode("cp437"))
            try:
                with Door(drop=path, silent=True, before_exit=fail):
                    path.unlink()
                    path.mkdir()
            except BaseExceptionGroup as errors:
                hook, native = errors.exceptions
                assert isinstance(hook, LookupError)
                assert isinstance(native, NativeError) and native.operation == "shutdown"
            else: assert False
        """)
        self.child("""
            from opendoors import Door, OwnershipError
            def fail():
                raise OwnershipError("exit hook")
            with Door(local=True, silent=True, before_exit=fail) as d:
                try: d.close()
                except OwnershipError as e: assert str(e) == "exit hook"
                else: assert False
        """)
