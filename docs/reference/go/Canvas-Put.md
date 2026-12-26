# `Canvas.Put` (Go)

Replace one glyph.

## Synopsis

```go
func (c *Canvas) Put(column, row int, g Glyph) error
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

Returns an error for invalid coordinates, scalar or width.

## Example

```go
err := frame.Put(0, 0, od.Glyph{Character: '♔', Width: 1, Attribute: 14,
    Foreground: 213, Background: 4})
```

## See also

[Terminal services](../../development/terminal-services.md)
