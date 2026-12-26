# `Door.supports_color` (Python)

Check whether the session supports temporary colors.

## Synopsis

```python
door.supports_color
```

## Description

Reads the current ANSI and AVATAR flags without sending a terminal probe.
DOORDROP monochrome mode disables color.

## Return value

True when the operation is available.

## Errors

Use during an active session. The usual session ownership and lifetime checks apply.

## Example

```python
available = door.supports_color
```

## See also

[`print`](Door-print.md)
