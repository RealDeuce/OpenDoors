# `od_supports_color()`

Check whether the session supports temporary colors.

## Synopsis

```c
BOOL od_supports_color(void);
```

## Description

Reads the current ANSI and AVATAR flags without sending a terminal probe.
DOORDROP monochrome mode disables color.

## Return value

True when the operation is available.

## Errors

Use during an active session. Returns false after shutdown.

## Example

```c
if (od_supports_color()) od_set_attrib(14);
```

## See also

[`od_write_literal`](od_write_literal.md)
