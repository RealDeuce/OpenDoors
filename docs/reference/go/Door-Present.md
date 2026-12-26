# `Door.Present` (Go)

Present changes to one display.

## Synopsis

```go
func (d *Door) Present(frame *Canvas, target Destination, mode CanvasMode) error
```

## Description

This uses origin (0, 0). See [positioned presentation](Door-PresentAt.md) to offset the frame.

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

```go
err := door.Present(frame, od.OutputRemote, od.CanvasMode{UTF8: true})
```

## See also

[Terminal services](../../development/terminal-services.md)
