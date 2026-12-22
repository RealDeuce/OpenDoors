"""Static checks for the public installed package. Run with mypy --strict."""
from dataclasses import replace
from datetime import timedelta
from typing import assert_type

from opendoors import Door, InputEvent, Key, NativeError, Popup, PopupMenu, Reservation, User


def consume(door: Door, timeout: timedelta | None, error: NativeError) -> None:
    assert_type(door.read_key(), Key)
    assert_type(door.read_key(None), Key)
    assert_type(door.read_event(), InputEvent)
    assert_type(door.read_event(timeout=None), InputEvent)
    assert_type(door.read_key(timedelta()), Key | None)
    assert_type(door.read_event(timeout), InputEvent | None)
    assert_type(error.operation, str)
    assert_type(error.code, int)
    Door(errors="ignore")  # type: ignore[arg-type]
    Door.from_args([], errors="ignore")  # type: ignore[arg-type]

    assert_type(door.user, User)
    door.user = replace(door.user, location="Toronto")
    with door.request_reservation("scores") as ticket:
        assert_type(ticket, Reservation)
        assert_type(ticket.wait_until(door.elapsed + timedelta(seconds=1)), bool)
    with door.popup(PopupMenu(2, 4, ["^Play", "E^xit"])) as menu:
        assert_type(menu, Popup)
    settings: dict[str, str] = {}
    Door.from_args(config_file=True, on_config_line=settings.__setitem__)
    Door(before_exit=42)  # type: ignore[arg-type]
    Door(unknown_option=True)  # type: ignore[call-arg]
