# `Geometry::fits` (Rust)

Check full-screen dimensions.

## Synopsis

```rust
pub fn fits(&self, columns: u16, rows: u16) -> bool
```

Related type · [`Geometry`](types.md#geometry)

## Description

Compare a positive rectangle with the terminal size estimate.
This uses 80 by 25 when both dimensions are assumed, independently of page length. A smaller active
window can still constrain drawing.

## Return value

True when the rectangle fits.

## Errors

No session access or error result.

## Example

```rust
let wide = geometry.fits(80, 24);
```

## See also

[Terminal geometry](Door-geometry.md)
