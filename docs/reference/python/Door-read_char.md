# `Door.read_char` (Python)

Read one printable character or Enter.

## Synopsis

```python
door.read_char(*, echo=False, newline=False, mask=None, cancel=0, deadline=None) -> str | None
```

## Description

The reader ignores extended keys and reports Enter as CR.

Use one printable CP437 byte for `mask` and a `timedelta` for the deadline. The default is silent with no trailing newline. A mask requires echo. A nonzero cancel code interrupts the read. Deadlines use absolute session time.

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
