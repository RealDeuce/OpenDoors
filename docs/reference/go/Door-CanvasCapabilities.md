# `Door.CanvasCapabilities` (Go)

Check a requested canvas projection without drawing.

## Synopsis

```go
func (d *Door) CanvasCapabilities(frame *Canvas, target Destination, mode CanvasMode) (CanvasCapabilities, error)
```

## Description

Query a requested mode for one destination before painting. This uses
the presentation backend of the supplied canvas. It sends no frame and
leaves the last successful projection intact. For a remote ANSI caller
the mode is the application's declaration. The library cannot detect the
emulator's color palette, font or glyph widths.

Classic Windows consoles use PC attributes and one cell per glyph.
With Unicode requested, the fallback handles only the basic multilingual
plane (BMP). Higher scalars become question marks. The VT backend can
send full Unicode scalars, wide glyphs and palette indices. Enable wide
glyphs only with UTF-8.

## Return value

Effective `Unicode`, `Indexed`, `Wide` and `BMPOnly` flags. False Unicode means CP437. False indexed color means PC attributes.

## Errors

Returns an error for an invalid mode, closed owner or unavailable target.

## Example

```go
caps, err := door.CanvasCapabilities(frame, od.OutputRemote, od.CanvasMode{UTF8: true, Indexed: true})
```

## See also

[Terminal services](../../development/terminal-services.md)
