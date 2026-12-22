# `Door.clear_input` (Python)

Discard queued input and reset the decoder.

## Synopsis

```python
door.clear_input() -> None
```

## Description

Clears native type-ahead, any partial UTF-8 character, replayed input and the pending
CR LF pairing state. This affects both local and remote keys. Use it only when losing
already received data is acceptable. For a lossless transition to a protocol, finish
reading pending characters before switching to raw input.

## Return value

Returns `None` on success.

## Errors

A native queue failure can report `NativeError`. An operation that triggers native
shutdown reports `SessionEnded`.

## Example

`door` is inside its `with` block.

```python
door.clear_input()
door.print("Press a new key")
door.read_key()
```

## See also

[`Door.key_pending`](Door-key_pending.md),
[`Door.read_event`](Door-read_event.md),
[`Door.read_raw`](Door-read_raw.md),
[`od_clear_keybuffer`](../api/od_clear_keybuffer.md),
[Python exceptions](index.md#ownership-and-errors)
