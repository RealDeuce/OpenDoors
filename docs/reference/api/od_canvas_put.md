# `od_canvas_put()`

Replace one glyph.

## Synopsis

```c
BOOL od_canvas_put(tODCanvas *canvas, WORD column, WORD row, const tODGlyph *glyph);
```

## Description

Count columns and rows from zero. Supply one printable scalar and its
width in cells, either one or two. Replacing either half of a wide glyph
clears the other half. A wide glyph must fit inside the grid.
Use the PC attribute for classic output and supply both palette indices
for indexed output. The application determines the width of each scalar.

## Return value

TRUE when stored.

## Errors

Invalid input returns FALSE.

## Example

```c
tODGlyph cell = {0x2654, 1, 14, 213, 4};
BOOL ok = od_canvas_put(frame, 0, 0, &cell);
```

## See also

[Terminal services](../../development/terminal-services.md)
