# `Door::canvas_capabilities` (Rust)

Check a requested canvas projection without drawing.

## Synopsis

```rust
pub fn canvas_capabilities(&mut self, frame: &mut Canvas, target: Destination, mode: CanvasMode) -> Result<CanvasCapabilities>
```

Related types · [`Canvas`](types.md#canvas) · [`CanvasCapabilities`](types.md#canvascapabilities) · [`CanvasMode`](types.md#canvasmode) · [`Destination`](types.md#destination)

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

Returns an error for an invalid mode, closed owner or unavailable target.

## Example

```rust
let caps = door.canvas_capabilities(&mut frame, opendoors::Destination::Remote, Default::default())?;
```

## See also

[Terminal services](../../development/terminal-services.md)
