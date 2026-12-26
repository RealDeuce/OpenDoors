# `Canvas::put` (Rust)

Replace one glyph.

## Synopsis

```rust
pub fn put(&mut self, column: u16, row: u16, glyph: Glyph) -> Result<()>
```

Related types · [`Canvas`](types.md#canvas) · [`Glyph`](types.md#glyph)

## Description

Count columns and rows from zero. Supply one printable scalar and its
width in cells, either one or two. Replacing either half of a wide glyph
clears the other half. A wide glyph must fit inside the grid.
Use the PC attribute for classic output and supply both palette indices
for indexed output. The application determines the width of each scalar.

## Return value

Success after storing the glyph.

## Errors

Returns an error for invalid coordinates, scalar or width.

## Example

```rust
frame.put(0, 0, opendoors::Glyph { character: '♔', width: 1,
    attribute: 14, foreground: 213, background: 4 })?;
```

## See also

[Terminal services](../../development/terminal-services.md)
