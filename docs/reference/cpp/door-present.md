# `door::present` (C++20)

Present changes to one display.

## Synopsis

```cpp
void present(canvas& frame, destination target, canvas_mode mode = {});
void present(canvas& frame, destination target, canvas_mode mode, canvas_origin origin);
```

## Description

Use `canvas_origin{.column = 8, .row = 3}` for an eight-column,
three-row offset. Both values start at zero and can reach 65535.
C++ cursor methods take a zero-based row followed by a zero-based
column. Native C cursor functions take one-based coordinates.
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

Success even for an unchanged frame.

## Errors

Throws `error` for invalid options, an unavailable destination or output failure.

## Example

```cpp
door.present(frame, opendoors::destination::remote, {true, true, false}, {40, 12});
```

## See also

[Terminal services](../../development/terminal-services.md)
