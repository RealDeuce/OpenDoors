# `od_canvas_capabilities()`

Check a requested canvas projection without drawing.

## Synopsis

```c
WORD od_canvas_capabilities(tODCanvas *canvas, tODTerminal *terminal, WORD flags);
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
glyphs only with UTF-8. Pass the same flags and terminal as for [presentation](od_canvas_present.md).

## Return value

[`OD_CANVAS_AVAILABLE`](../constants/session.md#od_canvas_available) with
the effective [UTF-8](../constants/session.md#od_canvas_utf8),
[wide](../constants/session.md#od_canvas_wide) and
[indexed](../constants/session.md#od_canvas_indexed) bits.
[`OD_CANVAS_BMP_ONLY`](../constants/session.md#od_canvas_bmp_only)
replaces the UTF-8 bit on a classic Windows console. Neither glyph
bit means CP437. The destination bit is omitted.

## Errors

Zero indicates an invalid request or unavailable destination.

## Example

```c
WORD caps = od_canvas_capabilities(frame, NULL, OD_CANVAS_REMOTE | OD_CANVAS_INDEXED);
```

## See also

[Terminal services](../../development/terminal-services.md)
