# `Door.ClearDoorDeadline` (Go)

Remove the runtime limit.

## Synopsis

```go
func (d *Door) ClearDoorDeadline() error
```

## Description

Clears the relative or absolute runtime deadline and its pending
warning. This leaves the BBS balance, startup cap, host cutoff and
configured door messages alone.

## Return value

Nil on success.

## Errors

Returns an error for invalid arguments or an ended session.

## Example

```go
return d.ClearDoorDeadline()
```

## See also

[Door allowances](../api/od_set_door_time_limit.md), [Session deadline example](../../guides/common-tasks.md#set-a-session-deadline)
