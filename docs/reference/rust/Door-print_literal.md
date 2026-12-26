# `Door::print_literal` (Rust)

Display literal text in a temporary color where available.

## Synopsis

```rust
pub fn print_literal(&mut self, text: impl fmt::Display, attribute: u8) -> Result<()>
```

## Description

The usual CP437 conversion policy applies before output.
Percent signs and color markup pass through literally. Control characters
still have their terminal effects. The previous text attribute is restored
after the write. If it was unknown, the library selects light gray on black
(attribute 7). Monochrome and plain callers receive just the text.

## Return value

Ok(()) on success. Delivery to the remote terminal is unconfirmed.

## Errors

Session and text conversion errors are reported as for ordinary printing.

## Example

```rust
d.print_literal("100%", 14)?;
```

## See also

[`supports_color`](Door-supports_color.md), [`supports_cursor`](Door-supports_cursor.md)
