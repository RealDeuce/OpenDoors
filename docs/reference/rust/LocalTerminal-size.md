# `LocalTerminal::size` (Rust)

Measure the local editor.

## Synopsis

```rust
pub fn size(&self) -> Result<(u16, u16)>
```

Related type · [`LocalTerminal`](types.md#localterminal)

## Description

Measure the active editor viewport. Resize can change these values between calls.

## Return value

Columns and rows in that order.

## Errors

Returns an error if measurement fails.

## Example

```rust
let (columns, rows) = t.size()?;
```

## See also

[Standalone terminals](../../development/terminal-services.md)
