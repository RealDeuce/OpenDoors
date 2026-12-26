# `Door::supports_cursor` (Rust)

Check whether the session supports cursor positioning.

## Synopsis

```rust
pub fn supports_cursor(&mut self) -> Result<bool>
```

## Description

Reads the current ANSI and AVATAR flags without sending a terminal probe.
A monochrome graphics session can still position the cursor.

## Return value

True when the operation is available.

## Errors

Use during an active session. The usual session ownership and lifetime checks apply.

## Example

```rust
let available = d.supports_cursor()?;
```

## See also

[`print_literal`](Door-print_literal.md)
