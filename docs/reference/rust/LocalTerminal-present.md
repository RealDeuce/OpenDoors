# `LocalTerminal::present` (Rust)

Paint the standalone editor.

## Synopsis

```rust
pub fn present(&mut self, frame: &mut Canvas, mode: CanvasMode) -> Result<()>
```

Related types · [`Canvas`](types.md#canvas) · [`CanvasMode`](types.md#canvasmode) · [`LocalTerminal`](types.md#localterminal)

## Description

This uses origin (0, 0). See [positioned presentation](LocalTerminal-present_at.md) to offset the frame.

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
editor.present(&mut frame, Default::default())?;
```

## See also

[Terminal services](../../development/terminal-services.md)
