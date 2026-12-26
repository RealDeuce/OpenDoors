# `Canvas::invalidate` (Rust)

Invalidate one destination.

## Synopsis

```rust
pub fn invalidate(&mut self, target: Destination) -> Result<()>
```

Related types · [`Canvas`](types.md#canvas) · [`Destination`](types.md#destination)

## Description

Force the next presentation on that destination to redraw the visible
grid after external output. The other destination retains its baseline.

## Return value

Success after marking the destination.

## Errors

Returns an error if the target is not a single destination.

## Example

```rust
frame.invalidate(opendoors::Destination::Remote)?;
```

## See also

[Terminal services](../../development/terminal-services.md)
