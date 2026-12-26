# `Canvas.Close` (Go)

Release an independent grid.

## Synopsis

```go
func (c *Canvas) Close() error
```

## Description

Free the contents and both frame histories once. Do not access the grid during or after release.

## Return value

Nil on success, including repeated calls.

## Errors

Concurrent use returns `ErrBusy`.

## Example

```go
defer frame.Close()
```

## See also

[Terminal services](../../development/terminal-services.md)
