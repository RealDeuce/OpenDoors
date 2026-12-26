# `od_supports_cursor()`

Check whether the session supports cursor positioning.

## Synopsis

```c
BOOL od_supports_cursor(void);
```

## Description

Reads the current ANSI and AVATAR flags without sending a terminal probe.
A monochrome graphics session can still position the cursor.

## Return value

True when the operation is available.

## Errors

Use during an active session. Returns false after shutdown.

## Example

```c
if (od_supports_cursor()) od_set_cursor(1, 1);
```

## See also

[`od_write_literal`](od_write_literal.md)
