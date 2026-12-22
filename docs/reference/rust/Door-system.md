# `Door::system` (Rust)

Read the BBS identity and current node.

## Synopsis

```rust
pub fn system(&mut self) -> Result<SystemInfo>
```

## Description

The snapshot contains the BBS name, operator name and actual node selected at startup.
The launcher can override the configured default. Use the live node for per-node
paths. Keep the reservation registry path common to cooperating nodes. BBSDEV names
use UTF-8 even when the terminal uses CP437.

## Return value

`Ok(SystemInfo)` with `name`, `sysop` and `node`.

## Errors

Malformed UTF-8 in a BBSDEV field reports `Error::Encoding` under strict conversion.
Replacement mode substitutes U+FFFD. Borrow the active door on the opening thread. It
cannot cross threads.

## Example

`door` is a `&mut Door` in a function returning `opendoors::Result<()>`.

```rust
let bbs = door.system()?;
door.println(format_args!("{} - node {}", bbs.name, bbs.node))?;
```

## See also

[`Door::user`](Door-user.md),
[`DoorBuilder::node`](DoorBuilder-node.md),
[Rust errors](index.md#errors)
