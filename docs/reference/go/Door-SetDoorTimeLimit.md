# `Door.SetDoorTimeLimit` (Go)

Start, replace or clear a runtime door allowance.

## Synopsis

```go
func (d *Door) SetDoorTimeLimit(limit, warning time.Duration) error
```

## Description

Start a fresh allowance measured from this call. Pass zero to clear it.
A positive warning requests one notification when that many seconds or
fewer remain. Both durations must be whole seconds from 0 to 4294967295.

The kernel checks the limit during input and paging. On expiry the
[shutdown snapshot](../api/od_get_exit_info.md) records `ReasonDoorLimit`.
The BBS balance continues to count down normally. An earlier host deadline
still wins.

## Return value

Returns `nil` on success.

## Errors

Returns `ErrInvalidParameter` for an invalid duration or `ErrSessionEnded` after shutdown.

## Example

```go
if err := d.SetDoorTimeLimit(20*time.Minute, 5*time.Minute); err != nil {
    return err
}
```

## See also

[`Door.Poll`](Door-Poll.md), [`od_set_door_time_limit()`](../api/od_set_door_time_limit.md)
