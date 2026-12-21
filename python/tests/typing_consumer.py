"""Static checks for the public installed package. Run with mypy --strict."""
from datetime import timedelta
from typing import assert_type

from opendoors import Door, InputEvent, Key, NativeError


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
