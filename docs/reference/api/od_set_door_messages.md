# `od_set_door_messages()`

Customize the runtime warning and expiry text.

## Synopsis

```c
BOOL od_set_door_messages(const char *warning, const char *expiry);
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

True on success and false on failure.

## Errors

The function requires an active session. Invalid arguments set the parameter error.

## Example

```c
od_set_door_messages("\r\nFive minutes!\r\n", NULL);
```

## See also

[Door allowances](../api/od_set_door_time_limit.md), [Session deadline example](../../guides/common-tasks.md#set-a-session-deadline)
