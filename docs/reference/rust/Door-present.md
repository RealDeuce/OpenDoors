# `Door::present` (Rust)

Present changes to one display.

## Synopsis

```rust
pub fn present(&mut self, frame: &mut Canvas, target: Destination, mode: CanvasMode) -> Result<()>
```

Related types · [`Canvas`](types.md#canvas) · [`CanvasMode`](types.md#canvasmode) · [`Destination`](types.md#destination)

## Description

This uses origin (0, 0). See [positioned presentation](Door-present_at.md) to offset the frame.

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

Returns an error for invalid options, an unavailable destination or output failure.

## Example

```rust
door.present(&mut frame, opendoors::Destination::Remote, Default::default())?;
```

## See also

[Terminal services](../../development/terminal-services.md)
