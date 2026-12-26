# `od_canvas_present_at()`

Present changes to one display.

## Synopsis

```c
BOOL od_canvas_present_at(tODCanvas *canvas, tODTerminal *terminal, WORD flags, WORD left, WORD top);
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

For a session pass NULL as the terminal. To paint an editor pass its live
handle. Combine OD_CANVAS_UTF8, OD_CANVAS_WIDE and OD_CANVAS_INDEXED as
needed. Add OD_CANVAS_REMOTE only for the session caller.

## Return value

TRUE on success, including an unchanged frame.

## Errors

Invalid targets, unsupported modes or output failures return FALSE.

## Example

```c
BOOL ok = od_canvas_present_at(frame, NULL, OD_CANVAS_REMOTE | OD_CANVAS_UTF8, 40, 12);
```

## See also

[Terminal services](../../development/terminal-services.md)
