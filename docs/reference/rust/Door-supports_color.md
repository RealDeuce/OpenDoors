# `Door::supports_color` (Rust)

Check whether the session supports temporary colors.

## Synopsis

```rust
pub fn supports_color(&mut self) -> Result<bool>
```

## Description

Reads the current ANSI and AVATAR flags without sending a terminal probe.
DOORDROP monochrome mode disables color.

## Return value

True when the operation is available.

## Errors

Use during an active session. The usual session ownership and lifetime checks apply.

## Example

```rust
let available = d.supports_color()?;
```

## See also

[`print_literal`](Door-print_literal.md)
