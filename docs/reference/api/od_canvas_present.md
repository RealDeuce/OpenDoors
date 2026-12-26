# `od_canvas_present()`

Present changes to one display.

## Synopsis

```c
BOOL od_canvas_present(tODCanvas *canvas, tODTerminal *terminal, WORD flags);
```

## Description

This uses origin (0, 0). See [positioned presentation](od_canvas_present_at.md) to offset the frame.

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
BOOL ok = od_canvas_present(frame, NULL, OD_CANVAS_REMOTE | OD_CANVAS_UTF8);
```

## See also

[Terminal services](../../development/terminal-services.md)
