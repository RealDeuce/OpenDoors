# `LocalTerminal::close` (Rust)

Release the local console.

## Synopsis

```rust
pub fn close(self) -> Result<()>
```

Related type · [`LocalTerminal`](types.md#localterminal)

## Description

Restore the saved input mode and original display and release all owned
handles. Even if a restoration step fails the handle can no longer be used.
Explicit close lets the caller detect the failure.

## Return value

No data on success.

## Errors

Returns an error if restoration fails.

## Example

```rust
t.close()?;
```

## See also

[Standalone terminals](../../development/terminal-services.md)
