# `Door.SetDoorMessages` (Go)

Customize the runtime warning and expiry text.

## Synopsis

```go
func (d *Door) SetDoorMessages(warning, expiry *string) error
```

## Description

OpenDoors copies both strings, each limited to 255 CP437 bytes with
no embedded NUL. Supply literal text, including any desired line breaks.
Percent signs are ordinary text. Use a missing value to restore the
corresponding default and an empty string for no visible text.
Both messages remain in effect across changes of the runtime limit.

During input and operator paging the kernel delivers the message through
the usual time notification path. An installed time callback replaces
default display. Keep OpenDoors calls out of the callback. Host and
inactivity messages are independent.

## Return value

Nil on success.

## Errors

Returns an error for invalid arguments or an ended session.

## Example

```go
warning := "\r\nFive minutes!\r\n"
return d.SetDoorMessages(&warning, nil)
```

## See also

[Door allowances](../api/od_set_door_time_limit.md), [Session deadline example](../../guides/common-tasks.md#set-a-session-deadline)
