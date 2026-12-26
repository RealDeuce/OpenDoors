# `Door.read_cp437` (Python)

Read a line of CP437 bytes.

## Synopsis

```python
door.read_cp437(capacity: int, *, echo=False, newline=False, edit=True, mask=None, cancel=0, deadline=None, discard=False) -> bytes | None
```

## Description

Capacity is 1 through 65534 CP437 bytes. By default, overflow or an unmappable character rejects the entire line.

Use one printable CP437 byte for `mask` and a `timedelta` for the deadline. The default is silent with no trailing newline. A valid mask is ignored when echo is off. A nonzero cancel code interrupts the read. Deadlines use absolute session time.

Set `discard=True` to ignore excess and unrepresentable input. Backspace edits the last accepted character. Integer prompts remain strict.

## Return value

Returns the response or `None` on cancellation.

## Errors

Expiration raises `TimeoutError`. Invalid input raises `ValueError`.

## Example

```python
data = door.read_cp437(18, cancel=27)
```

## See also

[`od_read_prompt()`](../api/od_read_prompt.md)
