# `Canvas::new` (Rust)

Allocate an independent retained grid.

## Synopsis

```rust
pub fn new(columns: u16, rows: u16) -> Result<Self>
```

Related type · [`Canvas`](types.md#canvas)

## Description

Start with spaces in PC attribute 7. Dimensions are positive and fit
16 bits. The grid holds at most 1,048,576 cells. A 16-bit DOS allocation
also has to fit three copies of the grid in 60,000 bytes. No terminal or
door is required.

## Return value

An owned grid.

## Errors

Returns an error for invalid dimensions or allocation failure.

## Example

```rust
let mut frame = opendoors::Canvas::new(80, 24)?;
```

## See also

[Terminal services](../../development/terminal-services.md)
