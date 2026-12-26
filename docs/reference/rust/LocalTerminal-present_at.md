# `LocalTerminal::present_at` (Rust)

Paint the standalone editor.

## Synopsis

```rust
pub fn present_at(&mut self, frame: &mut Canvas, mode: CanvasMode, origin: (u16, u16)) -> Result<()>
```

Related types · [`Canvas`](types.md#canvas) · [`CanvasMode`](types.md#canvasmode) · [`LocalTerminal`](types.md#localterminal)

## Description

The origin is a zero-based column and row, each from 0 to 65535.
Only the part inside the viewport is painted. A clipped wide glyph
becomes a blank. Moving the origin repaints the visible cells on this
destination. The application owns any area left behind. An entirely
offscreen frame succeeds without writing.

Send changed runs since the last successful frame for this destination.
Use one target at a time. Select UTF-8, indexed color and wide glyphs
explicitly. Wide output requires UTF-8. The default projects to CP437
and classic color. No caller session is needed. The editor draws to its own console.

## Return value

Success even for an unchanged frame.

## Errors

Returns an error for invalid options, an unavailable destination or output failure.

## Example

```rust
editor.present_at(&mut frame, Default::default(), (40, 12))?;
```

## See also

[Terminal services](../../development/terminal-services.md)
