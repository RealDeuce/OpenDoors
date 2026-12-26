# `Door.read_char` (Python)

Read one printable character or Enter.

## Synopsis

```python
door.read_char(*, echo=False, newline=False, mask=None, cancel=0, deadline=None, controls=False, cp437_only=False) -> str | None
```

## Description

The reader ignores extended keys and reports Enter as CR.

Use one printable CP437 byte for `mask` and a `timedelta` for the deadline. The default is silent with no trailing newline. A valid mask is ignored when echo is off. A nonzero cancel code interrupts the read. Deadlines use absolute session time.

Set `controls=True` to accept Backspace and Ctrl-letter
characters. Remote DEL (`0x7F`) decodes to the extended Delete key and
is skipped, like Up. NUL is skipped. The cancel key takes precedence
for character events.

Use `cp437_only=True` to skip characters outside CP437 before echo or masking.
Skipped input leaves the absolute deadline unchanged. The filter
operates independently of control-key acceptance. It leaves line,
choice and numeric validation unchanged.

## Return value

Returns the response or `None` on cancellation.

## Errors

Expiration raises `TimeoutError`. Invalid input raises `ValueError`.

## Example

```python
key = door.read_char(deadline=door.elapsed + timedelta(seconds=10))
```

## See also

[`od_read_prompt()`](../api/od_read_prompt.md)
