# `canvas::put` (C++20)

Replace one glyph.

## Synopsis

```cpp
void put(unsigned column, unsigned row, glyph cell);
```

## Description

Count columns and rows from zero. Supply one printable scalar and its
width in cells, either one or two. Replacing either half of a wide glyph
clears the other half. A wide glyph must fit inside the grid.
Use the PC attribute for classic output and supply both palette indices
for indexed output. The application determines the width of each scalar.

## Return value

Success after storing the glyph.

## Errors

Throws `error` for invalid coordinates, scalar or width.

## Example

```cpp
frame.put(0, 0, {U'♔', 1, 14, 213, 4});
```

## See also

[Terminal services](../../development/terminal-services.md)
