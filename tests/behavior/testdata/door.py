"""Run one real caller through the synchronous public Python interface."""
from dataclasses import replace
from datetime import timedelta
from pathlib import Path
import os
import sys

from opendoors import Color, Door, LaunchOverrides, OperatorKey, SessionEnded, Unsupported, exit_info

scenario = os.environ["CASE"]
overrides = LaunchOverrides(security=18) if scenario == "lost" else LaunchOverrides()
registry = Path("nodes.syn") if scenario == "registry" else None
config = Door.from_args(overrides=overrides, registry=registry)
if scenario == "reject":
    sys.exit(0)
with config as door:
    assert door.exit_info is None and door.launch_settings.silent
    assert door.communications.uses_socket == (scenario not in ("stdio", "handle"))
    door.set_silent(False)
    assert not door.launch_settings.silent
    door.set_silent(True)
    assert door.launch_settings.silent
    u, s, t = door.user, door.system, door.terminal
    print(f"@open {u.name}|{u.location}|{s.name}|{u.security}|{s.node}|{t.columns}|{t.rows}|"
          f"{int(t.ansi)}{int(t.avatar)}{int(t.rip)}|{door.time_remaining // timedelta(minutes=1)}",
          file=sys.stderr)
    if registry:
        try:
            door.with_reservation("Players", lambda: None, timedelta())
        except TimeoutError:
            pass
        else:
            raise AssertionError("acquired another node's ticket")
    if scenario == "lines":
        assert door.read_event_until(door.elapsed) is None
    if scenario == "identity":
        print(f"@identity {u.id.decode()}|{u.name_bytes.decode()}|{u.alias}", file=sys.stderr)
        keys = replace(door.operator_keys, more_time=OperatorKey(), less_time=OperatorKey())
        door.operator_keys = keys
        assert door.operator_keys == keys
    if scenario == "bbsdev":
        print("@key", u.id.decode(), file=sys.stderr)
        assert door.write_raw("雪".encode(), timedelta(seconds=1)) == 3
    if scenario == "plain":
        try:
            door.set_color(Color.YELLOW, Color.BLACK)
        except Unsupported:
            pass
        else:
            raise AssertionError("expected a plain terminal")
    if scenario == "gap":
        door.set_color(Color.YELLOW, Color.BLACK)
    door.print("Renée `%> ")
    if scenario == "lost":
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
        if registry:
            door.with_reservation("Players", lambda: None, timedelta())
        if scenario == "gap":
            door.time_remaining = timedelta(minutes=15)

x = exit_info()
assert x is not None
print(f"@exit {int(x.reason)}|{x.errorlevel}|{int(x.hangup)}|{x.minutes_remaining}|"
      f"{int(x.ansi)}{int(x.rip)}", file=sys.stderr)
