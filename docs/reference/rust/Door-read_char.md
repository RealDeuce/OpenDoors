# `Door::read_char` (Rust)

Read one printable character or Enter.

## Synopsis

```rust
pub fn read_char(&mut self, options: ReadOptions) -> Result<Option<char>>
```

Related type · [`ReadOptions`](types.md#readoptions)

## Description

The reader ignores extended keys and reports Enter as CR.

Configure `ReadOptions` starting from `ReadOptions::default()`. The default is silent with no trailing newline. A valid mask is ignored when echo is off. A nonzero cancel code interrupts the read. Deadlines use absolute session time.

Set `ReadOptions.controls` to accept Backspace and Ctrl-letter
characters. Remote DEL (`0x7F`) decodes to the extended Delete key and
is skipped, like Up. NUL is skipped. The cancel key takes precedence
for character events.

Use `ReadOptions.cp437_only` to skip characters outside CP437 before echo or masking.
Skipped input leaves the absolute deadline unchanged. The filter
operates independently of control-key acceptance. It leaves line,
choice and numeric validation unchanged.

## Return value

Returns `Some` with the response or `None` on cancellation.

## Errors

An expired deadline returns `Error::Timeout`. Invalid input returns `Error::InvalidInput`.

A decoded event reader can retain a complete key for replay. Switching
to a prompt while it is pending returns `Error::Unsupported("pending decoded input")`.
Read the event with [read_event](Door-read_event.md) or [poll_input](Door-poll_input.md)
before retrying, or deliberately discard queued input with
[clear_input](Door-clear_input.md).

## Example

```rust
let key = door.read_char(ReadOptions::default())?;
```

## See also

[`od_read_prompt()`](../api/od_read_prompt.md)
