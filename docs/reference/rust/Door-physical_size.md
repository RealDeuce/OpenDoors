# `Door::physical_size` (Rust)

Measure the local output console.

## Synopsis

```rust
pub fn physical_size(&mut self) -> Result<Option<(u16, u16)>>
```

## Description

Read columns and rows from the current standard output terminal, even
during a remote session or when a drop file supplied larger dimensions.
This leaves the caller geometry, overrides and page length unchanged.
A redirected output stream, an unknown dimension or a platform without
a console size probe (including DOS) gives no measurement.

## Return value

Some columns and rows or None.

## Errors

Session errors are returned to the caller.

## Example

```rust
let size = d.physical_size()?;
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
