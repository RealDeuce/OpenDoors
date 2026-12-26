# `Door.read_int` (Python)

Read a bounded signed 32-bit integer.

## Synopsis

```python
door.read_int(minimum: int, maximum: int, *, default=None, invalid=None,
              invalid_fg=None, invalid_bg=Color.BLACK,
              echo=False, newline=False, edit=True, cancel: int | str = 0, deadline=None) -> int | None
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

Set `invalid_fg=Color.YELLOW` to color only the retry message.
The previous input attribute is restored before the next attempt. A plain
caller receives the same literal message. A nonblack background requires
a foreground.

Use a `timedelta` in session time for `deadline`. Set `cancel` to one
Unicode character or its integer code point. For example, `cancel="q"`
and `cancel=113` are equivalent. Zero disables cancellation.

## Return value

Returns an integer or `None` on cancellation.

## Errors

An invalid response without a retry message raises [InvalidInput](types.md#invalidinput),
a subclass of `ValueError`. An invalid range or default raises `ValueError`.
Expiry raises `TimeoutError`.

## Example

```python
price = door.read_int(minimum=5, maximum=20, default=11, invalid="Enter 5 to 20. ")
```

## See also

[`od_read_integer()`](../api/od_read_integer.md)
