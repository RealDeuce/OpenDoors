# `Door::read_cp437` (Rust)

Read a line of CP437 bytes.

## Synopsis

```rust
pub fn read_cp437(&mut self, capacity: usize, options: ReadOptions) -> Result<Option<Vec<u8>>>
```

Related type · [`ReadOptions`](types.md#readoptions)

## Description

Capacity is 1 through 65534 CP437 bytes. By default, overflow or an unmappable character rejects the entire line.

Configure `ReadOptions` starting from `ReadOptions::default()`. The default is silent with no trailing newline. A valid mask is ignored when echo is off. A nonzero cancel code interrupts the read. Deadlines use absolute session time.

Set `ReadOptions.discard` to ignore excess and unrepresentable input. Backspace edits the last accepted character. Integer prompts remain strict.

## Return value

Returns `Some` with the response or `None` on cancellation.

## Errors

An expired deadline returns `Error::Timeout`. Invalid input returns `Error::InvalidInput`.

## Example

```rust
let data = door.read_cp437(18, ReadOptions::default())?;
```

## See also

[`od_read_prompt()`](../api/od_read_prompt.md)
