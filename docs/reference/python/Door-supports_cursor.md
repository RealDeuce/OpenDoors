# `Door.supports_cursor` (Python)

Check whether the session supports cursor positioning.

## Synopsis

```python
door.supports_cursor
```

## Description

Reads the current ANSI and AVATAR flags without sending a terminal probe.
A monochrome graphics session can still position the cursor.

## Return value

True when the operation is available.

## Errors

Use during an active session. The usual session ownership and lifetime checks apply.

## Example

```python
available = door.supports_cursor
```

## See also

[`print`](Door-print.md)
