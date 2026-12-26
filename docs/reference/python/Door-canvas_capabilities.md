# `Door.canvas_capabilities` (Python)

Check a requested canvas projection without drawing.

## Synopsis

```python
door.canvas_capabilities(frame, target, mode=CanvasMode()) -> CanvasCapabilities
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

Effective `unicode`, `indexed`, `wide` and `bmp_only` flags. False Unicode means CP437. False indexed color means PC attributes.

## Errors

Raises an exception for an invalid mode, closed owner or unavailable target.

## Example

```python
caps = door.canvas_capabilities(frame, Destination.REMOTE, CanvasMode(indexed=True))
```

## See also

[Terminal services](../../development/terminal-services.md)
