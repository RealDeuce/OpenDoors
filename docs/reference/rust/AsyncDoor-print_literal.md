# `AsyncDoor::print_literal` (Rust)

Display literal text in a temporary color.

## Synopsis

```rust
pub async fn print_literal(&mut self, text: impl Into<String>, attribute: u8) -> Result<()>
```

Related type · [`AsyncDoor`](types.md#asyncdoor)

## Description

The worker applies the same encoding, plain fallback and attribute restoration as the synchronous operation.

## Return value

Ok(()) on success.

## Errors

Returns the worker or session error if the operation fails.

## Example

```rust
door.print_literal("100%", 14).await?;
```

## See also

[Synchronous printing](Door-print_literal.md)
