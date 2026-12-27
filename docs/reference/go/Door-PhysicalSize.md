# `Door.PhysicalSize` (Go)

Measure the local output console.

## Synopsis

```go
func (d *Door) PhysicalSize() (columns, rows int, ok bool, err error)
```

## Description

Read columns and rows from the current standard output terminal, even
during a remote session or when a drop file supplied larger dimensions.
This leaves the caller geometry, overrides and page length unchanged.
A redirected output stream, an unknown dimension or a platform without
a console size probe (including DOS) gives no measurement.

## Return value

The third result indicates a successful measurement.

## Errors

The last result reports session errors.

## Example

```go
w, h, ok, err := d.PhysicalSize()
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
