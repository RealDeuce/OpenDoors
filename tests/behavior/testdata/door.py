"""Run one real caller through the synchronous public Python interface."""
from dataclasses import replace
from datetime import timedelta
from pathlib import Path
import os
import sys

from opendoors import (
    ChatDecision, Color, Connection, Door, EditAction, Encoding, EofPolicy, FieldOptions,
    Inactivity, InputSource, KeyKind, LaunchOverrides, MultilineOptions, NativeError,
    OperatorKey, Personality, PopupMenu, Rect, SessionEnded, StatusLine, TelnetBinary,
    Unsupported, exit_info, split_command_line,
)

scenario = os.environ["CASE"]
if scenario == "editor":
    from opendoors import LocalTerminal
    with LocalTerminal() as t:
        assert t.size() == (80, 24)
        from opendoors import Canvas, CanvasMode, Glyph
        with Canvas(1, 1) as frame:
            frame.put(0, 0, Glyph("♔", 1, 14, 213, 4))
            assert t.canvas_capabilities(frame, CanvasMode(indexed=True)).indexed
            t.present(frame, CanvasMode(utf8=True, indexed=True), origin=(4, 2))
        def read():
            while (k := t.poll()) is None:
                pass
            return k
        assert read().kind == KeyKind.UP
        assert read().char == "é"
    LocalTerminal().close()
    assert sys.stdin.read(1) == "X"
    with Door(local=True, silent=True):
        pass
    sys.exit(0)
if scenario == "handle":
    from opendoors import is_stream_socket
    assert is_stream_socket(int(sys.argv[-1])) and not is_stream_socket(2)
if scenario == "lost":
    from opendoors import FileLock
    with FileLock("Ω.lck", shared=True, timeout=timedelta(), native=True):
        pass
    assert FileLock.try_acquire("game.lck") is None
    with FileLock("game.lck", shared=True, timeout=timedelta()):
        pass
    try:
        FileLock("game.lck", timeout=timedelta(milliseconds=25))
    except TimeoutError:
        pass
    else:
        raise AssertionError("exclusive lock bypassed C reader")
    player = FileLock("player.lck", timeout=timedelta())
    scores = FileLock("scores.lck", timeout=timedelta())
overrides = LaunchOverrides(security=18) if scenario == "lost" else LaunchOverrides()
registry = Path("nodes.syn") if scenario == "registry" else None
options = {"port": 0} if scenario == "stdio" else {}
policy = os.getenv("OD_TEST_POLICY", "")
if policy == "primary":
    options.update(wildcat_companions=False)
if policy.startswith("readonly"):
    options.update(drop_file_writeback=False, initial_rip_clear=False)
if policy.startswith("local-"):
    options = dict(local_stdio=True, eof_policy=EofPolicy.DISCONNECT if policy == "local-eof" else EofPolicy.CONNECTION_DEFAULT, drop_file_writeback=False)
if scenario == "chat":
    chat_events = []

    def decline_chat():
        chat_events.append("start")
        return ChatDecision.CANCEL

    options.update(before_chat=decline_chat, after_chat=lambda: chat_events.append("end"))
if scenario == "services":
    options["deferred_log_file"] = Path("session.log")
if scenario == "native":
    assert split_command_line(b'-MAXTIME "two words"') == [b"", b"-MAXTIME", b'"two', b'words"']
    options["native_args"] = ["-MAXTIME", "6"]
if scenario == "config":
    options["config_file"] = "door.cfg"
if scenario in ("identity", "bbsdev", "doordrop"):
    from opendoors import DropRecord, DropFileFormat
    path = Path(sys.argv[3])
    try:
        DropRecord.detect(path, DropFileFormat.DOR_INFO)
    except ValueError:
        pass
    else:
        raise AssertionError("accepted wrong format")
    if scenario == "identity":
        try:
            DropRecord.detect(".")
        except ValueError as exc:
            assert "ambiguous" in str(exc)
        else:
            raise AssertionError("ambiguous file")
        from opendoors import DropFileError, DropIssue
        blank = DropRecord.read("blank.dat", DropFileFormat.DOOR32, allow_blank_account=True)
        assert blank.id == blank.number == "" and blank.endpoint == "é"
        try:
            DropRecord.find(".", [DropFileFormat.BBS_DEV, DropFileFormat.DOOR32])
        except DropFileError as exc:
            assert exc.kind is DropIssue.INVALID
        else:
            raise AssertionError("skipped invalid file")
        record = DropRecord.find(".", [DropFileFormat.DOR_INFO, DropFileFormat.DOOR32, DropFileFormat.BBS_DEV])
        assert Path(record.path).name == "door32.sys"
    else:
        record = DropRecord.read("caller.data", DropFileFormat.BBS_DEV if scenario == "bbsdev" else DropFileFormat.DOOR_DROP)
        Path("caller.data").unlink()
    assert record.node == "7"
    if scenario == "identity":
        assert record.format == DropFileFormat.DOOR32 and record.encoding == Encoding.CP437
        assert (record.name, record.alias, record.number, record.connection) == ("RealDeuce", "MixedCASE", "65553", "telnet")
    elif scenario == "bbsdev":
        assert record.name == "Caller with original UTF-8 spelling beyond 36 bytes 🔑"
        assert record.id == "🔑:7" and record.encoding == Encoding.UTF8
    else:
        assert record.id == "ID-7"
    path.unlink()
    saved = record.source()
    if scenario == "identity":
        from opendoors import DropTransport
        assert record.transport is DropTransport.TELNET and record.handle == 0 and record.baud_rate == 38400
    assert saved.name == record.name and saved.security == "42" and saved.ansi is True
    if scenario == "identity":
        assert saved.baud == "38400" and saved.local_display is None
    elif scenario == "bbsdev":
        assert saved.local_display is False and saved.baud is None and saved.rows == "25"
    else:
        assert saved.seconds == "115" and saved.rows is None
    options["record"] = record
if scenario in ("dorinfo", "gap"):
    from opendoors import DropRecord, DropFileFormat
    dor = scenario == "dorinfo"
    path = Path(sys.argv[3])
    record = DropRecord.detect(path, DropFileFormat.DOR_INFO if dor else DropFileFormat.GAP)
    assert (record.node, record.name) == (("10", "CaLLeR") if dor else ("7", "Caller"))
    if dor:
        path.unlink()
    options["record"] = record
if scenario in ("application", "handle"):
    import argparse
    from opendoors import add_arguments
    parser = argparse.ArgumentParser(allow_abbrev=False)
    parser.add_argument("--maintain", action="store_true")
    add_arguments(parser)
    config = Door.from_namespace(parser.parse_args(), overrides=overrides, registry=registry, **options)
else:
    config = Door.from_args(overrides=overrides, registry=registry, **options)
if scenario == "reject":
    sys.exit(0)
with config as door:
    assert door.exit_info is None and door.launch_settings.silent
    assert door.communications.uses_socket == (scenario not in ("stdio", "handle", "notify"))
    door.set_silent(False)
    assert not door.launch_settings.silent
    door.set_silent(True)
    assert door.launch_settings.silent
    u, s, t = door.user, door.system, door.terminal
    print(f"@open {u.name}|{u.location}|{s.name}|{u.security}|{s.node}|{t.columns}|{t.rows}|"
          f"{int(t.ansi)}{int(t.avatar)}{int(t.rip)}|{door.time_remaining // timedelta(minutes=1)}",
          file=sys.stderr)
    if registry:
        with door.request_reservation("Players") as ticket:
            assert not ticket.wait_until(timedelta())
        try:
            door.with_reservation("Players", lambda: None, timedelta())
        except TimeoutError:
            pass
        else:
            raise AssertionError("acquired another node's ticket")
    if scenario == "lines":
        assert door.read_event_until(door.elapsed) is None
    if scenario == "identity":
        from opendoors import fit_text
        assert fit_text("Rene\u0301e李", 6, replacement="?") == "Renée?"
        assert fit_text("Rene\u0301e", 5) == "Renée"
        assert fit_text(" \x1bR\0enée\x7f🔑! ", 5) == "Renée"
        assert u.display_name == "Mixedcase"
        assert t.fits(80, 23) and not t.fits(80, 24)
        info = door.launch_info
        assert info.format == DropFileFormat.DOOR32 and not info.local and not info.has_source_key and info.source_number == info.source_id == "65553"
        print(f"@identity {u.id.decode()}|{u.name_bytes.decode()}|{u.alias}", file=sys.stderr)
        keys = replace(door.operator_keys, more_time=OperatorKey(), less_time=OperatorKey())
        door.operator_keys = keys
        assert door.operator_keys == keys
    if scenario == "bbsdev":
        gen = door.screen_generation
        assert door.physical_size is None
        door.poll()
        assert door.screen_generation == gen
        print("@key", u.id.decode(), file=sys.stderr)
        assert door.write_raw("雪".encode(), timedelta(seconds=1)) == 3
        assert door.screen_generation[0] == gen[0] and door.screen_generation[1] != gen[1]
    if scenario == "plain":
        try:
            door.set_color(Color.YELLOW, Color.BLACK)
        except Unsupported:
            pass
        else:
            raise AssertionError("expected a plain terminal")
    if scenario == "gap":
        door.set_color(Color.YELLOW, Color.BLACK)
    if scenario == "legacy":
        assert Path(door.launch_settings.drop_file) == Path(os.environ["EXPECT_PATH"])
        assert door.connection == Connection.CONNECTED
        Door.notify_hangup()
        assert door.connection == Connection.CONNECTED
        assert door.set_unsolicited_output(False)
        assert not door.set_unsolicited_output(False)
        door.reset_inactivity()
        door.sleep(timedelta(milliseconds=1))
    if scenario == "stdio":
        assert not door.local_display_is_tty and not door.autodetect().ansi
    if scenario == "telnet":
        info = door.telnet_binary
        assert info.mode == TelnetBinary.BOTH and not info.reported
        assert door.write_raw(b"\r\xff", timedelta(seconds=1)) == 2
    if scenario == "events":
        try:
            door.set_dtr(True)
        except NativeError as exc:
            assert exc.code == 8
        else:
            raise AssertionError("raised DTR on a socket")
        for enabled in (False, True):
            door.eight_bit = enabled
            assert door.eight_bit == enabled
        door.clear_input()
        assert not door.key_pending()
    if scenario == "services":
        door.open_log()
        door.log("Vote recorded 100%")
        door.run_command("printf audit > child.txt; exit 3")
        assert door.run_program(Path("/bin/sh"), ["-c", "exit $RESULT"], env={"RESULT": "7"}) == 7
    if scenario == "menu":
        door.send_file("banner")
        door.send_file_section("parts.asc", "TWO")
        door.list_files("FILES.BBS")
    if scenario == "operator":
        def open_bitmap():
            with door.bitmap(32, 24, 2):
                raise AssertionError("bitmap opened without a display")

        for op in (open_bitmap, lambda: door.set_personality(Personality.STANDARD),
                   lambda: setattr(door, "status_line", StatusLine.NORMAL)):
            try:
                op()
            except Unsupported:
                continue
            raise AssertionError("unexpected operator display support")
    if scenario == "bitmap":
        door.set_silent(False)
    if scenario == "geometry" or scenario == "identity":
        from opendoors import SizeSource
        g = door.geometry
        want = (100, 23, SizeSource.SUPPLIED) if scenario == "geometry" else (80, 25, SizeSource.ASSUMED)
        assert (g.columns, g.rows, g.row_source) == want
        assert (g.page_length, g.page_source, g.column_source) == (23, want[2], want[2])
    door.print("Renée `%> ")
    if scenario.startswith("page-"):
        from opendoors import Pager
        data = b"A\r\nB\nC\r\nD\rE\n\fF\r"
        for i in range(len(data)+1):
            page = Pager(0)
            for chunk in (data[:i], b"", data[i:]):
                assert door.page_chunk(page, chunk) == len(chunk)
            door.finish_page(page)
            door.finish_page(page)
    if scenario == "pager":
        from opendoors import Pager
        page = Pager(2, 1)
        assert door.page_chunk(page, b"A\r") == 2
        rest = Path("ref.txt").read_bytes()
        while rest:
            n = door.page_chunk(page, rest)
            if not n:
                k = door.pause("More?")
                if k == 'q':
                    break
                if k == '=':
                    page.rows = 0
                page.lines = 0
            rest = rest[n:]
        assert not rest and not page.rows
        assert door.page_chunk(Pager(1), b"E\nskip") == 2
        assert door.pause("End?") == "q"
    if scenario == "on-demand":
        from opendoors import ChoicePage
        page = ChoicePage(total=65539, size=2, first=65536, previous="< ", next="> ", quit="Q",
                          label_attribute=4, prompt_attribute=2)
        door.set_attribute(7)
        while True:
            labels = ["A","B"] if page.first == 65536 else ["C"]
            page.first, selected = door.select_page(labels, page)
            if selected:
                break
        assert page.first == 65538 and door.select_page(["C"], page) is None
    if scenario == "choices":
        assert door.pause("Any?") == "\0"
        assert door.pause("Enter?", enter_only=True) == "\r"
        assert door.select(["One","Two","Three"], page_size=2) == 2
        assert door.select(["One"]) is None
    if scenario == "frame":
        while not door.key_pending():
            door.sleep(timedelta(milliseconds=1))
        assert door.poll_input() is None
        door.print("!")
        for _ in range(10):
            door.sleep(timedelta(milliseconds=10))
            door.poll()
        e = door.poll_input()
        assert e.event.key.kind == KeyKind.UP
        assert e.arrival + timedelta(milliseconds=30) <= door.elapsed
        assert door.poll_input().event.key.char == "🔑"
        for _ in range(30):
            door.sleep(timedelta(milliseconds=10))
            door.poll()
        door.print("?")
        for _ in range(10):
            door.sleep(timedelta(milliseconds=10))
            door.poll()
        for c in "\x1b[A":
            assert door.poll_input().event.key.char == c
        try:
            door.poll_input()
            raise AssertionError("expected an interrupted character")
        except UnicodeError:
            pass
        e = door.poll_input()
        assert e.event.key.char == "X" and e.arrival >= timedelta(milliseconds=250)
    if scenario == "canvas":
        from opendoors import Canvas, CanvasMode, Glyph, Destination
        remote = Destination.REMOTE
        mode = CanvasMode(utf8=True, indexed=True, wide=True)
        with Canvas(3, 1) as c:
            caps = door.canvas_capabilities(c, remote, mode)
            assert caps.unicode and caps.indexed and caps.wide and not caps.bmp_only
            c.put(0, 0, Glyph("é", 1, 14, 213, 4))
            c.put(1, 0, Glyph("丁", 2, 14, 213, 4))
            door.present(c, remote, mode)
            door.present(c, remote, mode)
            door.present(c, remote, mode, origin=(40, 12))
            door.present(c, remote, mode, origin=(40, 12))
            door.present(c, remote, mode, origin=(98, 39))
            door.present(c, remote, mode, origin=(65535, 65535))
            door.present(c, remote, mode)
            c.put(1, 0, Glyph("X", 1, 14, 213, 4))
            door.present(c, remote, mode)
            c.put(0, 0, Glyph("\xa0", 1, 14, 213, 4))
            door.present(c, remote)
            c.invalidate(Destination.LOCAL)
            door.present(c, remote)
            c.invalidate(remote)
            door.present(c, remote)
            door.print("!")
            door.present(c, remote)
    if scenario in ("batch","batch-plain"):
        if door.supports_color:
            door.set_attribute(7)
        door.print("|")
        runs = [("A", Color.RED), ("%", Color.RED), ("B", Color.GREEN)]
        for text, fg in runs:
            door.print(text, fg=fg)
        door.print("!|")
        door.print_batch(runs)
        door.print("!")
    if scenario == "literal" or scenario == "fallback":
        graphics = scenario == "literal"
        assert door.supports_color == door.supports_cursor == graphics
        if graphics:
            door.set_attribute(14)
        door.print("\x60red\x60%é", fg=Color.RED)
        assert door.pause("Go?", newline=False, fg=Color.RED) == "x"
        door.print("!")
    if scenario == "integer":
        assert door.read_int(minimum=5,maximum=20,invalid="!", invalid_fg=Color.YELLOW) == 18
        assert door.read_int(minimum=5,maximum=20,default=11) == 11
        assert door.read_int(minimum=-(2**31),maximum=0) == -(2**31)
    if scenario.endswith("-warning"):
        door.set_door_messages("[warn]")
        door.set_door_time_limit(timedelta(seconds=10), timedelta(seconds=9))
        mask = b"*" if scenario == "mask-warning" else None
        assert door.read_cp437(2, echo=scenario != "silent-warning", mask=mask, discard=True) == b"aX"
        assert door.read_char(controls=True) == "\b"
        assert door.read_char(controls=True) == "\x05"
    if scenario == "prompt":
        try:
            door.read_line_with(8, deadline=timedelta())
        except TimeoutError:
            pass
        else:
            raise AssertionError("expired input deadline")
        assert door.read_line_with(8) == "pasS"
        door.print("|")
        assert door.read_cp437(8, echo=True, mask=b"*") == b"\x82"
        assert door.read_line_with(4) == "🔑"
        assert door.answer("PQ", default="P", echo=True, newline=True) == "P"
        assert door.read_char() == "🔑"
        assert door.read_char(cp437_only=True, echo=True) == "é"
        assert door.read_char(cp437_only=True, controls=True) == "\b"
        assert door.read_char() == "a"
        assert door.answer("PQ") == "Q"
        assert door.read_line_with(8, cancel=3) is None
        for key in ("\r", "🔑"):
            assert door.read_line_with(8, cancel=key) is None
    if scenario == "bitmap":
        with door.bitmap(32, 24, 2) as bitmap:
            bitmap.present(bytes([1]) + bytes(32 * 24 - 1), 32, [(0, 0, 0), (255, 255, 255)])
            bitmap.set_pointer_visible(False)
            bitmap.set_pointer_visible(True)
            bitmap.wait(timedelta())
    if scenario == "chat":
        from opendoors import PagePolicy, Paging
        policy = door.session_policy
        door.session_policy = replace(policy, page=Paging(PagePolicy.NEVER))
        assert not door.can_page()
        door.session_policy = replace(policy, page=Paging(start_minute=0, end_minute=0))
        assert door.can_page()
        door.page_sysop()
        door.chat()
        assert chat_events == ["start", "end"] and not door.chat_active
    if scenario == "menu":
        assert door.hotkey_menu("menu.asc", b"Q") == ord("Q")
        assert door.popup_menu(PopupMenu(0, 0, ["^Alpha", "^Beta"])) == 1
    if scenario == "screen":
        door.clear_screen()
        door.restore_local_screen(door.save_local_screen())
        assert not door.try_set_cursor(40, 0)
        assert door.try_set_cursor(1, 0)
        door.print("AB")
        assert door.cursor == (1, 2)
        cells = door.read_cells(Rect(0, 1, 1, 1))
        door.scroll(Rect(0, 0, 4, 3), 1)
        assert door.cell(0, 0).character == "A"
        with door.window(Rect(0, 0, 15, 6), "Box"):
            assert door.cell(0, 0).character != "A"
        assert door.cell(0, 0).character == "A"
        door.draw_box(Rect(1, 4, 9, 9))
        area = Rect(90, 30, 91, 30)
        door.write_cells(area, cells)
        assert door.screen_snapshot_size > 4004
        screen = door.save_screen()
        door.set_cursor(30, 90)
        door.clear_line()
        assert door.cell(30, 90).character == " "
        door.restore_screen(screen)
        assert door.read_cells(area) == cells
    if scenario == "render":
        cp = Encoding.CP437.encode_text("é雪", replacement=b"?")
        assert cp == b"\x82?" and Encoding.CP437.decode_bytes(cp) == "é?"
        assert door.parse_color("bright red on blue") == 0x1c
        door.clear_screen()
        door.print_colored("`bright red on blue`100%")
        door.repeat("é", 2)
        door.write_encoded(b"X")
        assert door.cell(0, 3).character == "%" and door.cell(0, 3).attribute == 0x1c
        assert door.cell(0, 4).character == "é" and door.cell(0, 6).character == "X"
        for fragment in (b"\x1b[3;", b"2", b"HYZ"):
            door.write_emulated(fragment)
        assert door.cell(2, 1).character == "Y" and door.cell(2, 2).character == "Z"
    if scenario == "edit":
        opts = FieldOptions(row=2, password=True, blank="*", allow_cancel=True)
        field = door.edit_field("??????", b"old", opts)
        assert field.action == EditAction.CANCELLED and field.bytes == b"old"
        assert door.edit_multiline(options=MultilineOptions(capacity=128)).bytes == b"Yo"
    if scenario == "events":
        event = door.read_event(timedelta(seconds=1))
        assert event.source == InputSource.REMOTE and event.key.char == "🔑"
        assert door.read_key().kind == KeyKind.UP
        assert door.read_raw(1, timedelta(seconds=1)) == b"\0"
    if scenario == "legacy":
        assert not door.set_unsolicited_output(True)
    if scenario == "notify":
        assert door.connection == Connection.CONNECTED
        print("@answer", door.answer("PQ"), file=sys.stderr)
        Door.notify_hangup()
    if scenario == "deadline":
        door.set_door_messages(expiry="Done!")
        try:
            door.set_door_deadline(timedelta())
        except SessionEnded:
            pass
        else:
            raise AssertionError("deadline zero")
    elif scenario in ("limit", "hostcut"):
        from opendoors import TimeSource
        limit = scenario == "limit"
        door.set_door_time_limit(timedelta(seconds=10))
        door.clear_door_deadline()
        assert door.time_budget().source == (TimeSource.STARTUP if limit else TimeSource.HOST)
        if policy:
            door.set_door_messages("5% left", "Out!")
            door.set_door_deadline(door.elapsed + timedelta(seconds=2), timedelta(seconds=1))
        else:
            door.set_door_time_limit(timedelta(seconds=2 if limit else 10), warning=timedelta(seconds=1))
        budget = door.time_budget()
        assert budget.sampled_at <= door.elapsed
        assert budget.source == (TimeSource.DOOR if limit else TimeSource.HOST)
        assert budget.remaining == timedelta(seconds=2 if limit else 1)
        assert door.time_remaining == timedelta(minutes=20 if limit else 1)
        if limit:
            door.time_remaining = timedelta(minutes=15)
        try:
            door.page_sysop()
        except SessionEnded:
            pass
        else:
            raise AssertionError("paging outlived deadline")
    elif scenario in ("idle", "expired"):
        assert door.set_unsolicited_output(False)
        if scenario == "idle":
            door.inactivity = Inactivity(timedelta(seconds=1))
            door.reset_inactivity()
        else:
            door.time_remaining = timedelta()
        try:
            door.read_key()
        except SessionEnded:
            pass
        else:
            raise AssertionError("expected shutdown during read")
    elif scenario == "poll-close":
        received = []
        try:
            while True:
                event = door.poll_input()
                if event is not None:
                    received.append(event.event.key.char)
        except SessionEnded:
            assert received == ["x", "\x1b"], received
    elif scenario in ("lost", "notify") or policy == "local-eof":
        try:
            while True:
                door.poll()
        except SessionEnded:
            pass
        try:
            door.set_silent(False)
        except SessionEnded:
            pass
        else:
            raise AssertionError("silent mode change succeeded after shutdown")
    else:
        if scenario == "lines":
            print("@lines", "|".join(door.read_line(3) for _ in range(3)), file=sys.stderr)
        if scenario == "lf":
            print("@lf", door.read_line(3), file=sys.stderr)
        print("@answer", door.answer("PQ"), file=sys.stderr)
        if scenario == "telnet":
            info = door.telnet_binary
            assert info.mode == TelnetBinary.RECEIVE and info.reported
        if registry:
            door.with_reservation("Players", lambda: None, timedelta())
        if scenario == "gap":
            door.time_remaining = timedelta(minutes=15)

if scenario == "lost":
    try:
        FileLock("player.lck", shared=True, timeout=timedelta())
    except TimeoutError:
        pass
    else:
        raise AssertionError("lost independent lock")
    with FileLock("game.lck", timeout=timedelta(milliseconds=250)):
        pass
    player.close()
    scores.close()

assert door.writeback_info.code == 0
x = exit_info()
assert x is not None
print(f"@exit {int(x.reason)}|{x.errorlevel}|{int(x.hangup)}|{x.minutes_remaining}|"
      f"{int(x.ansi)}{int(x.rip)}", file=sys.stderr)
