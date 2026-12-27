# `od_clear_door_deadline()`

Remove the runtime limit.

## Synopsis

```c
BOOL od_clear_door_deadline(void);
```

## Description

Clears the relative or absolute runtime deadline and its pending
warning. This leaves the BBS balance, startup cap, host cutoff and
configured door messages alone.

## Return value

True on success and false on failure.

## Errors

The function requires an active session. Invalid arguments set the parameter error.

## Example

```c
od_clear_door_deadline();
```

## See also

[Door allowances](../api/od_set_door_time_limit.md), [Session deadline example](../../guides/common-tasks.md#set-a-session-deadline)
