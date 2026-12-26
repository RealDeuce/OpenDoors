# `Canvas.Invalidate` (Go)

Invalidate one destination.

## Synopsis

```go
func (c *Canvas) Invalidate(target Destination) error
```

## Description

Force the next presentation on that destination to redraw the visible
grid after external output. The other destination retains its baseline.

## Return value

Success after marking the destination.

## Errors

Returns an error if the target is not a single destination.

## Example

```go
err := frame.Invalidate(od.OutputRemote)
```

## See also

[Terminal services](../../development/terminal-services.md)
