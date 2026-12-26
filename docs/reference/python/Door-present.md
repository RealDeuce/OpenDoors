# `Door.present` (Python)

Present changes to one display.

## Synopsis

```python
door.present(frame, target, mode=CanvasMode(), *, origin=(0, 0))
```

## Description

The origin is a zero-based column and row, each from 0 to 65535.
Only the part inside the viewport is painted. A clipped wide glyph
becomes a blank. Moving the origin repaints the visible cells on this
destination. The application owns any area left behind. An entirely
offscreen frame succeeds without writing.

Send changed runs since the last successful frame for this destination.
Use one target at a time. Select UTF-8, indexed color and wide glyphs
explicitly. Wide output requires UTF-8. The default projects to CP437
and classic color. The caller must support ANSI cursor addressing.
The local session display must be enabled and measurable.
See the terminal guide for console fallback, cursor and clipping rules.
A failed write invalidates the frame so the next presentation can repaint.

## Return value

None.

## Errors

Invalid options or an unavailable destination raise an exception.

## Example

```python
from opendoors import Canvas, CanvasMode, Destination, Glyph

with Canvas(80, 24) as frame:
    frame.put(0, 0, Glyph("♔", 1, 14, 213, 4))
    door.present(frame, Destination.REMOTE, CanvasMode(utf8=True, indexed=True), origin=(40, 12))
```

## See also

[Terminal services](../../development/terminal-services.md)
