# `Door.read_int` (Python)

Read a bounded signed 32-bit integer.

## Synopsis

```python
door.read_int(minimum: int, maximum: int, *, default=None, invalid=None,
              echo=False, newline=False, edit=True, cancel=0, deadline=None) -> int | None
```

## Description

Accept an optional sign and decimal digits within the inclusive bounds.
The line holds at most 11 characters including the sign. Leading zeroes
are decimal. Empty input selects a supplied default. The reader rejects
an entire out-of-range, nonnumeric or overlong line. For example, `0200`
cannot supply 20 to a prompt accepting 5 through 20.

By default an invalid response returns immediately. Supply an invalid-input
message to print it literally and retry. An empty message retries silently.
All attempts share the same absolute deadline. Echo and trailing newline
are independent and both default to off.

Use a `timedelta` in session time for `deadline` and a character code for `cancel`.

## Return value

Returns an integer or `None` on cancellation.

## Errors

Invalid input raises `ValueError` and expiry raises `TimeoutError`.

## Example

```python
price = door.read_int(minimum=5, maximum=20, default=11, invalid="Enter 5 to 20. ")
```

## See also

[`od_read_integer()`](../api/od_read_integer.md)
