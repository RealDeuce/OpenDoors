# `Door.elapsed` (Python)

Elapsed session time with millisecond resolution.

## Synopsis

```python
door.elapsed: timedelta
```

## Description

Use this clock as the time base for absolute input, graphics and reservation
deadlines. The Unix and Windows clocks use monotonic time measured
in milliseconds.

## Return value

A `datetime.timedelta`.

## Errors

Use the active session on its owner thread. Invalid access raises `OwnershipError`.
Native shutdown can raise `SessionEnded`.

## Example

Inside an active `Door` context, with the session named `door`.

```python
from datetime import timedelta

end = door.elapsed + timedelta(seconds=10)
event = door.read_event_until(end)
```

## See also

[`Door.read_event_until`](Door-read_event_until.md),
[`Door.sleep`](Door-sleep.md),
[`od_get_time`](../api/od_get_time.md),
[Python operations](operations.md),
[Exceptions](index.md#ownership-and-errors)
