"""Report terminal capabilities and wait up to ten seconds for a key."""
from datetime import timedelta
from opendoors import Door

with Door.from_args(name="Terminal") as door:
    t = door.terminal
    if t.ansi or t.avatar:
        door.print_colored("`bright cyan`Terminal`grey`\r\n")
    door.println(f"{t.columns}x{t.rows} {t.encoding}, 8-bit: {str(t.eight_bit).lower()}")
    door.println(f"ANSI: {t.ansi}, AVATAR: {t.avatar}, RIP: {t.rip}")
    door.println("Press a key within ten seconds.")
    event = door.read_event_until(door.elapsed + timedelta(seconds=10))
    if event is None:
        door.println("Time is up.")
    else:
        key = event.key
        label = f"Char({key.char!r})" if key.char is not None else key.kind.value
        door.println(f"{event.source.title()}: {label}")
