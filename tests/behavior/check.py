"""Exercise the same caller scenarios through five independent public consumers."""
from contextlib import contextmanager
import csv
import json
import os
from pathlib import Path
import re
import select
import socket
import subprocess
import sys
import tempfile
import time

sys.dont_write_bytecode = True
from build import HERE, ROOT, build

# Name, graphics, username/UTF-8 override, live minutes, restored minutes.
CASES = [
    ("editor", "off", False, 0, 0),
    ("poll-close", "off", False, 20, 45),
    ("frame", "off", True, 20, 45),
    ("geometry", "off", False, 20, 45),
    ("canvas", "ansi", False, 20, 45),
    ("batch", "ansi", False, 20, 45),
    ("batch-plain", "off", False, 20, 45),
    ("literal", "avatar", False, 20, 45),
    ("fallback", "off", False, 20, 45),
    ("page-nvt", "off", False, 20, 45),
    ("page-binary", "off", False, 20, 45),
    ("page-raw", "off", False, 20, 45),
    ("pager", "off", False, 20, 45),
    ("on-demand", "avatar", False, 20, 45),
    ("choices", "off", False, 20, 45),
    ("integer", "off", False, 20, 45),
    ("edit-warning", "off", True, 20, 45),
    ("mask-warning", "off", True, 20, 45),
    ("silent-warning", "off", True, 20, 45),
    ("prompt", "off", True, 20, 45),
    ("primary", "off", False, 20, 45),
    ("readonly", "off", False, 20, 27),
    ("readonly-lost", "rip", False, 20, 27),
    ("readonly-limit", "off", False, 20, 22),
    ("local-stream", "off", False, 20, 45),
    ("local-eof", "off", False, 20, 45),
    ("local-raw", "off", False, 20, 45),
    ("local-serial", "off", False, 20, 45),
    ("limit", "off", False, 20, 40),
    ("deadline", "off", False, 20, 45),
    ("hostcut", "off", False, 1, 0),
    ("telnet", "off", False, 20, 45),
    ("operator", "off", False, 20, 45),
    ("chat", "off", False, 20, 45),
    ("menu", "ansi", False, 20, 45),
    ("services", "off", False, 20, 45),
    ("screen", "ansi", False, 20, 45),
    ("render", "ansi", False, 20, 45),
    ("edit", "ansi", False, 20, 45),
    ("events", "off", True, 20, 45),
    ("native", "off", False, 6, 45),
    ("config", "off", False, 8, 45),
    ("dorinfo", "off", False, 20, 45),
    ("identity", "off", False, 7, 45),
    ("legacy", "ansi", False, 20, 45),
    ("handle", "off", False, 20, 45),
    ("lost", "rip", False, 20, 45),
    ("plain", "off", False, 20, 45),
    ("lines", "off", False, 20, 45),
    ("lf", "off", False, 20, 45),
    ("registry", "off", False, 20, 45),
    ("gap", "avatar", True, 20, 40),
    ("bbsdev", "off", True, 20, 32767),
    ("doordrop", "ansi", True, 2, 2),
    ("idle", "off", False, 20, 45),
    ("expired", "off", False, 20, 25),
    ("notify", "off", False, 20, 32767),
    ("stdio", "off", False, 20, 32767),
]
X11 = ("bitmap", "off", False, 20, 45)
FLAGS = {"ansi": "100", "rip": "101", "avatar": "110", "off": "000"}


def check_scope():
    """Keep an explicit boundary even for operations with no shared test yet."""
    manifest = json.loads((ROOT / "tests/acceptance/public-contract.json").read_text())
    functions = {row["name"] for row in manifest["coverage"]
                 if row["kind"] in ("function", "personality-function")}
    total = len(functions)
    isolated = set()
    covered = set()
    named = set()
    with (HERE / "scope.tsv").open(encoding="utf-8") as f:
        rows = csv.reader(f, delimiter="\t")
        next(rows)
        for cases, names, boundary in rows:
            if not cases or not names or not boundary.strip():
                raise ValueError(f"incomplete scope entry on line {rows.line_num}")
            for name in names.split():
                if name not in functions:
                    raise ValueError(f"unknown or repeated function {name}")
                functions.remove(name)
                if cases == "isolated":
                    isolated.add(name)
                elif cases != "open":
                    covered.add(name)
                    named.update(cases.split())
    if functions:
        raise ValueError(f"functions without a review disposition: {sorted(functions)}")
    equal("documented scenarios", named, {case[0] for case in [*CASES, X11]})
    print(f"Shared scenarios including optional X11 exercise part of {len(covered)}/{total} native operations. "
          f"{len(isolated)} reviewed separately. "
          f"{total - len(covered) - len(isolated)} await review.", flush=True)


def dropfile(root, scenario):
    if scenario == "dorinfo":
        return root / "DorInfoA.Def", "Board\nSys\nOp\nCOM0\n38400\n8N1\nCaLLeR\n\nCity\n1\n42\n45\n"
    if scenario == "bbsdev":
        path, text = dropfile(root, "stdio")
        return path, text.replace("Caller", "Caller with original UTF-8 spelling beyond 36 bytes 🔑")
    if scenario in ("stdio", "notify"):
        return root / "BBSDEV.DRP", (
            "1.0\nstdio\n\nCaller\n🔑:7\n80\n25\nY\nN\n1.332\n\nIBM437\nen-US\n"
            "Host\nOriginal BBS\nOperator\n42\n7\nN\n")
    if scenario == "hostcut":
        path, text = dropfile(root, "doordrop")
        return path, text.replace("TIME_LEFT=115", "TIME_LEFT=1")
    if scenario == "doordrop":
        return root / "DOORDROP.INI", (
            "[file]\nFILE_TIME=2026-10-31T12:00:00\nFILE_UTF8=1\n"
            "[system]\nSYS_SOFTWARE=Host\nSYS_NAME=Original BBS\nSYS_OP=Op\nSYS_NODE_NUM=7\n"
            "[session]\nTIME_LEFT=115\n[comm]\nCOMM_TYPE=local\n[user]\nUSER_REALNAME=Caller\n"
            "USER_KEY=ID-7\n[terminal]\nTERM_TYPE=ansi\n[x-sbbs]\nX_SBBS_LEVEL=42\n")
    if scenario in ("gap", "limit"):
        fields = ["0"] * 31
        for index, value in {0: "COM0:STDIO", 2: "8N1", 3: "7", 4: "N", 9: "Caller",
                             10: "Home", 11: "555-1212", 12: "555-1213", 13: "unused",
                             14: "42", 17: "2700", 18: "45", 19: "GR", 20: "30",
                             23: "plain protocol", 24: "01-02-24", 25: "17"}.items():
            fields[index] = value
        return root / "door.sys", "\n".join(fields) + "\n"
    if scenario == "identity":
        lines = "2\n0\n38400\nHost\n65553\nRealDeuce\nMixedCASE\n42\n45\n1\n7\nextension\n"
        (root / "blank.dat").write_bytes(lines.replace("65553", "").replace("2\n0\n", "0\né\n").encode("cp437"))
        return root / "door32.sys", lines
    # Type 2 would normally select Telnet. Only the explicit connection is usable.
    return root / "door32.sys", "2\n0\n38400\nHost\n17\nCaller\nAlias\n42\n45\n1\n7\n"


def equal(label, actual, expected):
    if actual != expected:
        raise AssertionError(f"{label} expected {expected!r}, got {actual!r}")


def child_env(scenario):
    env = dict(os.environ, CASE=scenario, OPENDOORS_LOCAL_DISPLAY="x11" if scenario == "bitmap" else "off", PYTHONUTF8="1")
    for name in ("PYTHONPATH", "PYTHONOPTIMIZE", "DOORDROP_INI", "BBSDEV_DRP", "TASK",
                 "DOOR", "DORINFO", "RA", "BBS", "SBBSNNUM", "PCBOARD"):
        env.pop(name, None)
    return env


@contextmanager
def ticket_holder(root, scenario):
    if scenario not in ("registry", "lost"):
        yield None
        return
    # The remote client polls while a separate local C session owns the ticket.
    with subprocess.Popen([root.parent / "c"], cwd=root, stdin=subprocess.PIPE,
                          stderr=subprocess.PIPE, stdout=subprocess.DEVNULL,
                          env=child_env("lockholder" if scenario == "lost" else "holder")) as holder:
        try:
            if not select.select([holder.stderr], [], [], 5)[0]:
                raise TimeoutError("C ticket holder")
            equal("ticket holder", holder.stderr.readline(), b"ready\n")
            yield holder
        finally:
            if holder.poll() is None:
                holder.kill()


@contextmanager
def channel(serial):
    if serial:
        # Keep the slave open while draining the master after child exit.
        import tty
        master, slave = os.openpty()
        with os.fdopen(master, "r+b", buffering=0) as peer, os.fdopen(slave, "r+b", buffering=0) as stream:
            tty.setraw(slave)
            yield stream, peer
    else:
        with socket.create_server(("127.0.0.1", 0)) as server, \
                socket.create_connection(server.getsockname()) as peer, server.accept()[0] as stream:
            yield stream, peer


def exchange(cmd, root, scenario, stream, peer, prompt, holder, policy, serial):
    env = dict(child_env(scenario), OD_TEST_POLICY=policy, EXPECT_PATH=str(root / "door32.sys"), BBSDEV_DRP="invalid-relative-path", TASK="9")
    if scenario == "telnet":
        env["LC_ALL"] = "C.UTF-8"
    stdio = not serial and scenario in ("stdio", "notify")
    child = subprocess.Popen(cmd, cwd=root, env=env, stdin=subprocess.PIPE,
                             stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                             pass_fds=() if stdio else (stream.fileno(),))
    if not serial:
        stream.close()
    output = bytearray()
    source = child.stdout if stdio else peer
    end = time.monotonic() + 8
    try:
        # No typeahead until a complete prompt has actually reached the caller.
        while prompt not in output:
            if not select.select([source], [], [], max(0, end - time.monotonic()))[0]:
                raise TimeoutError("prompt")
            part = os.read(source.fileno(), 4096)
            if not part:
                break
            output.extend(part)
            if len(output) > 16384:
                raise ValueError("excessive caller output")
        if prompt in output:
            keys = b"a\bB\r\nC\r0200\rxp" if scenario == "lines" else b"xp"
            if scenario == "frame":
                peer.sendall(b"\x1b")
                # The caller withholds the rest until the door has drawn its next frame.
                if not select.select([peer], [], [], 1)[0]:
                    raise TimeoutError("frame on partial Escape")
                output.extend(peer.recv(1))
                peer.sendall("[A🔑\x1b".encode())
                # The second ESC and the late suffix must be queued before polling.
                if not select.select([peer], [], [], 2)[0]:
                    raise TimeoutError("late suffix")
                output.extend(peer.recv(1))
                keys = b"[A\xc3Xp"
            if scenario in ("literal","fallback"):
                keys = b"xp"
            if scenario == "pager":
                keys = b"x=qp"
            if scenario == "on-demand":
                keys = b"npn1qp"
            if scenario == "choices":
                keys = b"\x1b[Ax\r\nnpn21qp"
            if scenario == "integer":
                keys = b"0200\r\n9999999999999999\n12x\r19\b8\r\n\r\n-2147483648\np"
            if scenario.endswith("-warning"):
                peer.sendall("a🔑bc".encode())
                while b"[warn]" not in output:
                    if not select.select([peer], [], [], 3)[0]:
                        raise TimeoutError("kernel warning during prompt")
                    chunk = peer.recv(256)
                    if not chunk:
                        raise AssertionError(f"closed during warning {output!r}")
                    output.extend(chunk)
                keys = b"\bX\r\n\x7f\x1b[A\b\x05p"
            if scenario == "prompt":
                peer.sendall(b"pass\bS\r")
                # Hold back LF until the first read has actually returned.
                if not select.select([peer], [], [], max(0, end - time.monotonic()))[0]:
                    raise TimeoutError("CR should complete the first read")
                output.extend(peer.recv(1))
                keys = "\néx\b\n🔑\r\n\x1b[A\r\n\x1b[A🔑🔑é🔑\x7f\x08aq\x03\r\n🔑p".encode()
            if scenario == "lf":
                keys = b"a\nb\rp"
            if scenario == "chat":
                keys = b"\rp"
            if scenario == "menu":
                keys = b"qbp"
            if scenario == "edit":
                keys = b"Secret\x1b[D\b\x1bYo\x1ap"
            if scenario == "events":
                keys = "🔑\x1b[A\x00p".encode()
            if scenario == "telnet":
                # WILL STATUS, STATUS IS WILL BINARY, WONT STATUS, then user input.
                keys = bytes([255, 251, 5, 255, 250, 5, 0, 251, 0, 255, 240, 255, 252, 5]) + b"p"
            if scenario == "lost":
                # The C maintenance process exits without releasing its shared lock.
                holder.kill()
                holder.wait(timeout=5)
            elif holder:
                holder.communicate(b"x", timeout=5)
                equal("holder shutdown", holder.returncode, 0)
            if scenario == "lost":
                peer.close()
            elif scenario == "poll-close":
                # A final Escape stays in the incremental decoder until its
                # inter-byte deadline, even after the socket reaches EOF.
                peer.sendall(b"x\x1b")
                peer.shutdown(socket.SHUT_WR)
            elif policy == "local-eof":
                peer.shutdown(socket.SHUT_WR)
            elif serial:
                os.write(peer.fileno(), keys)
            elif stdio:
                child.stdin.write(keys)
                child.stdin.flush()
            elif scenario not in ("deadline", "idle", "expired", "limit", "hostcut"):
                peer.sendall(keys)
        # Keep stdin open until the child exits. EOF is a separate disconnect.
        child.wait(timeout=max(0.1, end - time.monotonic()))
        stdout, stderr = child.communicate()
        if stdio:
            output.extend(stdout)
        elif serial:
            equal("no fallback to stdout", stdout, b"")
            while select.select([peer], [], [], 0)[0]:
                output.extend(os.read(peer.fileno(), 4096))
        elif scenario != "lost":
            peer.settimeout(1)
            while part := peer.recv(4096):
                output.extend(part)
    except (OSError, ValueError, AssertionError, subprocess.TimeoutExpired) as exc:
        child.kill()
        _, stderr = child.communicate()
        raise RuntimeError(f"{exc}, wire={output!r}, stderr={stderr[:1200]!r}") from exc
    finally:
        if child.poll() is None:
            child.kill()
            child.wait()
    if child.returncode or prompt not in output:
        raise AssertionError(f"exit={child.returncode}, wire={output!r}, stderr={stderr[:1200]!r}")
    return bytes(output), [s for s in stderr.decode().splitlines() if s.startswith("@")]


def exercise(language, program, case, root):
    scenario, graphics, utf8, live, restored = case
    if scenario == "editor":
        import runpy
        terminal = runpy.run_path(str(HERE.parent / "acceptance/terminal.py"))
        trace = terminal["exercise"](program, cwd=root, env=child_env(scenario))
        assert b"\x1b[3;5H" in trace, trace
        assert trace.count(b"38;5;213;48;5;4m\xe2\x99\x94") == 1, trace
        return
    policy = scenario if scenario in ("primary", "readonly", "readonly-lost", "readonly-limit", "local-stream") else ""
    eof = scenario == "local-eof"
    raw = eof or scenario == "local-raw"
    serial = raw or scenario == "local-serial"
    if serial:
        scenario, policy = "stdio", "local-eof" if eof else "local-stream"
        path, record = dropfile(root, "legacy")
    elif policy:
        path, record = dropfile(root, "gap")
        if policy == "local-stream":
            scenario = "stdio"
            record = record.replace("COM0:STDIO", "COM2:")
        else:
            scenario = {"readonly-lost": "lost", "readonly-limit": "limit"}.get(policy, "plain")
            # Only the complete 52-field layout admits Wildcat companions.
            record += "0\n" * 21
            sidecar = root / "SYSINFO.DAT"
            extra = b"Station\n38400\n03\nN\nY\n027\n0014\n08\n9\n010\n0091\n65535\n-2\nY\n\n016\n017\n018\n"
            sidecar.write_bytes(extra)
    else:
        path, record = dropfile(root, scenario)
    if scenario == "menu":
        for name, data in {"banner.asc": "Welcome", "parts.asc": "@#ONE\nskip\n@#TWO\nshow\n",
                           "FILES.BBS": " Files\nMISSING.ZIP  Test\n", "menu.asc": "Choose"}.items():
            (root / name).write_text(data, encoding="ascii")
    if scenario == "config":
        (root / "door.cfg").write_text("MaximumDoorTime 8\n", encoding="ascii")
    if scenario == "identity":
        (root / "BbSdEv.DrP").write_text("invalid", encoding="ascii")
    if scenario == "pager":
        (root / "ref.txt").write_bytes(b"\nB\fC\nD\n!\f")
    if scenario in ("bbsdev", "doordrop"):
        (root / "caller.data").write_text(record, encoding="utf-8")
    path.write_text(record, encoding="utf-8")
    prompt = "Renée `%> ".encode("utf-8" if utf8 else "cp437")
    with channel(serial and not raw) as (stream, peer):
        fd = str(stream.fileno())
        if serial:
            record = record.replace("2\n0\n38400\n", f"1\n{fd}\n0\n")
            path.write_text(record, encoding="ascii")
        elif scenario in ("canvas", "telnet", "page-nvt", "page-binary"):
            record = record.replace("2\n0\n", f"2\n{fd}\n")
            path.write_text(record, encoding="ascii")
        if language == "C":
            args = [path, fd, graphics, str(int(utf8))]
        else:
            args = ["--silent", "--drop", path, "--node", ("7" if scenario == "notify" or policy.startswith("local-") else "0"), "--time-left", "20",
                    "--security", "0",
                    "--location", "Portland", "--bbs-name", "Test BBS", "--graphics", graphics]
            if scenario in ("legacy", "telnet", "page-binary"):
                args.extend(["--telnet-binary", "both"])
            if scenario == "identity":
                args.extend(["--time", "7"])
            else:
                args.extend(["--columns", "100", "--rows", "23" if scenario == "geometry" else "40"])
            if scenario not in ("stdio", "notify", "telnet", "page-binary", "page-nvt", "canvas"):
                args.extend(["--handle" if scenario == "handle" else "--socket", fd])
            if utf8:
                args.extend(["--username", "Guest", "--cp437-utf8"])
        with ticket_holder(root, scenario) as holder:
            # Synchronize on ASCII so a wrong locale gives a byte mismatch, not a timeout.
            marker = b"\x60%> " if scenario == "telnet" else prompt
            wire, seen = exchange(program + args, root, scenario, stream, peer, marker, holder, policy, serial)

    bits = FLAGS[graphics]
    name = "Guest" if utf8 else "Caller"
    lost = scenario == "lost"
    node = {"stdio": 0, "notify": 7}.get(scenario, 1)
    if policy.startswith("local-"):
        node = 7
    dimensions = "100|23" if scenario == "geometry" else "100|40"
    if scenario == "identity":
        name, dimensions = "Realdeuce", "80|23"
    expected = [f"@open {name}|Portland|Test BBS|{18 if lost else 0}|{node}|{dimensions}|{bits}|{live}"]
    if scenario == "identity":
        # Preserving original caller data must leave the legacy ID unchanged.
        expected.append("@identity 17:Realdeuce|Realdeuce|Mixedcase")
    if scenario == "bbsdev":
        expected.append("@key 🔑:7")
        prompt = "雪".encode() + prompt
    if scenario == "lines":
        expected.append("@lines B|C|020")
    if scenario == "lf":
        # od_input_str uses the historical LF filter. Decoded editors accept LF.
        line = "ab" if language == "C" else "a"
        expected.append("@lf " + line)
    if not lost and not eof and scenario not in ("poll-close", "deadline", "idle", "expired", "limit", "hostcut"):
        expected.append("@answer P")
    cause = {"deadline": 6, "limit": 6, "hostcut": 3, "lost": 1, "notify": 1, "expired": 3, "idle": 4}.get(scenario, 0)
    if eof or scenario == "poll-close":
        cause = 1
    level = 3 if cause == 6 else cause
    expected.append(f"@exit {cause}|{level}|{int(cause == 4)}|{restored}|{bits[0]}{bits[2]}")
    equal("public observations", seen, expected)
    if scenario == "lines":
        equal("line editing and echo", wire, prompt + b"a\b \bB\r\nC\r\n020\r\n")
    elif scenario == "frame":
        equal("frame before continuation", wire, prompt + b"!?")
    elif scenario == "canvas":
        def packet(column, payload, row=1):
            return b"\x1b7\x1b[?7l\x1b[" + str(row).encode() + b";" + str(column).encode() + b"H" + payload + b"\x1b[?7h\x1b8"
        style = b"\x1b[0;38;5;213;48;5;4m"
        original = packet(1, style + "é丁".encode())
        classic = packet(1, b"\x1b[0;93;40m\xff\xffX\x1b[0;37;40m ")
        equal("retained Telnet frames", wire, b"\xff\xfd\x05" + prompt + original +
              packet(41, style + "é丁".encode(), 13) + packet(99, style + "é ".encode(), 40) + original +
              packet(2, style + b"X\x1b[0;38;5;7;48;5;0m ") + classic + classic + b"!" + classic)
    elif scenario in ("batch","batch-plain"):
        initial, separate, batched = wire.removeprefix(prompt).split(b"|")
        equal("batch literal", re.sub(rb"\x1b\[[0-9;]*m",b"",batched), b"A%B!")
        if scenario == "batch-plain":
            equal("batch fallback", initial+separate, batched)
        else:
            def colors(stream):
                attr = 7
                result = []
                for chunk in re.finditer(rb"\x1b\[([0-9;]*)m|(.)",stream):
                    if chunk[1] is None:
                        result.append((chunk[2],attr))
                        continue
                    for code in map(int,chunk[1].split(b";")):
                        if code == 0: attr = 7
                        elif 30 <= code <= 37: attr = code-30
                return result
            equal("batch cells", colors(batched), [(b"A",1),(b"%",1),(b"B",2),(b"!",7)])
            equal("same cells", colors(separate), colors(batched))
            equal("transitions", (separate.count(b"\x1b["),batched.count(b"\x1b[")),(6,3))
            assert len(batched) < len(separate)
    elif scenario == "literal":
        equal("temporary color", wire, prompt + b"\x16\x01\x0e" + b"\x16\x01\x04" + b"\x60red\x60%\x82" + b"\x16\x01\x0e\x16\x01\x04Go?\x16\x01\x0e!")
    elif scenario == "fallback":
        equal("literal fallback", wire, prompt + b"\x60red\x60%\x82Go?!")
    elif scenario.startswith("page-"):
        bare = b"\r\0" if scenario == "page-nvt" else b"\r"
        prefix = b"" if scenario == "page-raw" else b"\xff\xfd\x05"
        expected_page = b"A\r\nB\r\nC\r\nD" + bare + b"E\r\nF" + bare
        equal("all splits and repeated finish", wire,
              prefix + prompt + expected_page * (len(b"A\r\nB\nC\r\nD\rE\n\fF\r")+1))
    elif scenario == "pager":
        equal("pager boundaries", wire, prompt + b"A\r\nMore?\r\nBMore?\r\nC\r\nD\r\n!E\r\nEnd?\r\n")
    elif scenario == "on-demand":
        color = b"\x16\x01"
        first = color+b"\x04"+b"1. A\r\n2. B\r\n"+color+b"\x02< > Q\r\n"+color+b"\x07"
        last = color+b"\x04"+b"1. C\r\n"+color+b"\x02< Q\r\n"+color+b"\x07"
        equal("dynamic selection", wire, prompt+color+b"\x07"+(first+last)*2+last)
    elif scenario == "choices":
        first = b"1. One\r\n2. Two\r\n[N]ext [Q]uit\r\n"
        last = b"1. Three\r\n[P]rev [Q]uit\r\n"
        equal("pause and navigation", wire, prompt + b"Any?\r\nEnter?\r\n" +
              (first + last) * 2 + b"1. One\r\n[Q]uit\r\n")
    elif scenario == "integer":
        equal("whole-number rejection and retry", wire, prompt + b"!!!")
    elif scenario.endswith("-warning"):
        before, after = {"edit-warning": (b"ab", b"\b \bX"),
                         "mask-warning": (b"**", b"\b \b*"),
                         "silent-warning": (b"", b"")}[scenario]
        equal("editing through warning", wire, prompt + before + b"[warn]" + after)
    elif scenario == "prompt":
        equal("prompt echo", wire, prompt + b"|**\b \bP\r\n\xc3\xa9")
    elif scenario == "deadline":
        equal("already reached", wire, prompt + b"Done!")
    elif scenario in ("limit", "hostcut"):
        if not wire.startswith(prompt) or b"Blank line to cancel" not in wire:
            raise AssertionError(f"expected native page prompt: {wire!r}")
        if policy == "readonly-limit":
            equal("custom warning and deadline", (wire.count(b"5% left"), wire.count(b"Out!")), (1, 1))
        equal("one door warning", wire.count(b"Door time remaining"), int(scenario == "limit" and not policy))
        equal("door expiration", wire.count(b"Door time limit reached"), int(scenario == "limit" and not policy))
    elif scenario == "chat":
        if (not wire.startswith(prompt) or b"Blank line to cancel" not in wire
                or b"placed you in chat" in wire or wire.count(b"Chat mode ended.") != 1):
            raise AssertionError(f"page cancellation and chat hooks: {wire!r}")
    elif scenario == "menu":
        for token in (b"Welcome", b"show", b"MISSING.ZIP"):
            if token not in wire or b"skip" in wire:
                raise AssertionError(f"menu file selection: {wire[:240]!r}")
    elif scenario == "screen":
        if not wire.startswith(prompt) or b"Box" not in wire or wire.count(b"AB") < 2:
            raise AssertionError(f"window and snapshot echo: {wire[:200]!r}")
    elif scenario == "render":
        if not wire.startswith(prompt) or b"100%\x82\x82X" not in wire or b"YZ" not in wire:
            raise AssertionError(f"markup, CP437 and emulation: {wire[:250]!r}")
    elif scenario == "edit":
        if (not wire.startswith(prompt) or b"\x1b[3;5H* " not in wire
                or b"***" not in wire or b"Yo" not in wire):
            raise AssertionError(f"masked field and multiline echo: {wire[:250]!r}")
    elif scenario == "stdio":
        equal("terminal detection over pipes", wire, b"\x1b[6n\r    \r\r\x1b[!\r   \r" + prompt)
    elif scenario == "telnet":
        equal("Telnet framing and STATUS exchange", wire,
              b"\xff\xfd\x05\r\xff\xff" + prompt + b"\xff\xfa\x05\x01\xff\xf0\xff\xfe\x05")
    elif scenario == "lf":
        equal("LF termination", wire, prompt + line.encode() + b"\r\n")
    elif graphics == "avatar":
        equal("AVATAR yellow foreground", wire, b"\x16\x01\x0e" + prompt)
    elif policy == "readonly-lost":
        equal("skip initial RIP clear", wire, prompt)
    elif graphics == "rip":
        # od_clr_scr resets the RIP text window and homes the ANSI cursor.
        equal("RIP startup", wire, b"!|*!|w0000270M12\x1b[2J\x1b[1;1H" + prompt)
    else:
        equal("literal prompt and no answer echo", wire, prompt)
    if scenario == "services":
        equal("log message", (root / "session.log").read_bytes().count(b"Vote recorded 100%"), 1)
        equal("shell command", (root / "child.txt").read_bytes(), b"audit")
    if policy and not policy.startswith("local-"):
        equal("companion unchanged", sidecar.read_bytes(), extra)
    if policy == "primary":
        equal("primary writeback", path.read_text().splitlines()[9], "Caller")
    elif policy:
        equal("unchanged primary", path.read_bytes(), record.encode())
    elif scenario in ("gap", "limit"):
        fields = path.read_text(encoding="cp437").splitlines()
        equal("DOOR.SYS writeback", [fields[i] for i in (0, 3, 9, 10, 14, 17, 18, 19, 20)],
              ["COM0:STDIO", "7", "Caller", "Home", "42", "2400", "40", "GR", "30"])
    elif scenario in ("identity", "bbsdev", "doordrop", "dorinfo"):
        equal("saved record was used", path.exists(), False)
    else:
        equal("unchanged caller record", path.read_bytes(), record.encode())


def audit(programs, work):
    equal("public consumers", set(programs), {"C", "C++", "Go", "Rust", "Python"})
    failures = []
    for case in CASES:
        for language, command in programs.items():
            with tempfile.TemporaryDirectory(dir=work, prefix="node-" * 14) as node:
                try:
                    exercise(language, command, case, Path(node))
                except Exception as exc:
                    failures.append(f"{case[0]} / {language}: {exc}")
                    print(failures[-1], flush=True)
    count = len(CASES) * len(programs)
    print(f"{count - len(failures)}/{count} session scenarios passed")
    for language, command in programs.items():
        if language == "C":
            continue
        count += 1
        result = subprocess.run(command + ["--maintain", "--help"], cwd=work,
                                capture_output=True, env=child_env("application"), timeout=8)
        help_text = result.stdout + result.stderr
        flags = (b"-maintain", b"-socket", b"-time-left", b"-username", b"-rows")
        if result.returncode or not all(flag in help_text for flag in flags) or b"@open" in help_text:
            failures.append(f"{language} application help: {help_text!r}")
            print(failures[-1])
    for invalid in (["--graphics", "on"], ["--security", "65536"], ["--rows", "0"],
                    ["--handle", "3", "--socket", "4"], ["--time-left", "32768"],
                    ["--telnet-binary", "invalid"]):
        for language, command in programs.items():
            if language == "C":
                continue  # C has no portable parser.
            count += 1
            result = subprocess.run(command + invalid, cwd=work, capture_output=True,
                                    env=child_env("reject"), timeout=8)
            if result.returncode != 2 or b"panic:" in result.stderr:
                error = f"{language} {invalid}: expected rejection, got {result.returncode} {result.stderr!r}"
                failures.append(error)
                print(error)
    subprocess.run([sys.executable, "-B", work / "caller.py"], cwd=work,
                   env=child_env("greeting"), timeout=75, check=True)
    count += len(programs)
    print(f"{count - len(failures)}/{count} total checks passed")
    if failures:
        raise SystemExit(1)


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    display = parser.add_mutually_exclusive_group()
    display.add_argument("--bundled-x11", action="store_true",
                         help="exercise bundled Rust, Go and Python X11 windows on DISPLAY")
    display.add_argument("--x11", action="store_true", help="also exercise an X11 window on DISPLAY")
    parser.add_argument("--case", action="append", choices=[case[0] for case in [*CASES, X11]],
                        help="limit session tests to this case (repeatable)")
    args = parser.parse_args()
    check_scope()
    if args.x11 or args.bundled_x11:
        CASES.append(X11)
    elif args.case and "bitmap" in args.case:
        parser.error("--case bitmap requires --x11 or --bundled-x11")
    if args.case:
        CASES = [case for case in CASES if case[0] in args.case]
    if os.name != "posix" or not __debug__:
        sys.exit("Run with a POSIX Python interpreter without -O")
    with tempfile.TemporaryDirectory(prefix="opendoors-audit-") as directory:
        work = Path(directory).resolve()
        audit(build(work, x11=args.x11 or args.bundled_x11, bundled=args.bundled_x11), work)
