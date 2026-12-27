# `od_set_door_deadline()`

Replace the runtime allowance with an absolute session deadline.

## Synopsis

```c
BOOL od_set_door_deadline(DWORD seconds, WORD millis, DWORD warningSeconds);
```

## Description

Use the [session clock](../api/od_get_time.md). Seconds must fit an
unsigned 32-bit value and the fractional part is 0 through 999 milliseconds.
Bindings round finer durations up to milliseconds. The warning threshold
is in whole seconds. Zero disables the warning. If already inside the
warning window, the next kernel check warns once.

A reached deadline, including time zero, runs the kernel immediately.
Returning sessions can then read the shutdown snapshot. To remove the
limit use [clear](../api/od_clear_door_deadline.md).

## Return value

True on success and false on failure.

## Errors

The function requires an active session. Invalid arguments set the parameter error.

## Example

```c
od_set_door_deadline(301, 0, 300);
```

## See also

[Door allowances](../api/od_set_door_time_limit.md), [Session deadline example](../../guides/common-tasks.md#set-a-session-deadline)
