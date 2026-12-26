# `Door.set_door_time_limit` (Python)

Start, replace or clear a runtime door allowance.

## Synopsis

```python
door.set_door_time_limit(limit: timedelta, warning: timedelta = timedelta()) -> None
```

## Description

Start a fresh allowance measured from this call. Pass zero to clear it.
A positive warning requests one notification when that many seconds or
fewer remain. Both durations must be whole seconds from 0 to 4294967295.

The kernel checks the limit during input and paging. On expiry the
[shutdown snapshot](../api/od_get_exit_info.md) records `ExitReason.DOOR_LIMIT`.
The BBS balance continues to count down normally. An earlier host deadline
still wins. With `AsyncDoor`, await the same method.

## Return value

Returns `None` on success.

## Errors

Pass `timedelta` values or receive `TypeError`. Invalid durations raise `ValueError`.

## Example

```python
door.set_door_time_limit(timedelta(minutes=20), warning=timedelta(minutes=5))
```

## See also

[`Door.poll`](Door-poll.md), [`od_set_door_time_limit()`](../api/od_set_door_time_limit.md)
