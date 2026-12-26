# `LocalTerminal::open` (Rust)

Acquire a local editor console.

## Synopsis

```rust
pub fn open() -> Result<Self>
```

Related type · [`LocalTerminal`](types.md#localterminal)

## Description

Use one owner before the first door session. Unix requires a controlling
terminal with VT alternate screen support and UTF-8 input. Windows uses a
private console buffer. Standard streams remain available for other uses.
Close before starting the door. The session initialization attempt is
still available after a successful close.

## Return value

An exclusive terminal owner.

## Errors

Returns an error if busy or unavailable.

## Example

```rust
let mut t = opendoors::LocalTerminal::open()?;
```

## See also

[Standalone terminals](../../development/terminal-services.md)
