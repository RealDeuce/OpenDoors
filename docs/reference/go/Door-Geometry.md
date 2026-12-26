# `Door.Geometry` (Go)

Read terminal size and page length with their sources.

## Synopsis

```go
func (d *Door) Geometry() (Geometry, error)
```

## Description

A supplied size wins for each axis. For a local caller with an unspecified
axis, the library queries standard output on Unix and the console window
on Windows each time. A remote session never uses the operator's screen.
DOS and unavailable consoles use the fallback. Without other information
the estimate is 80 columns by 25 rows, or 80 by 24 for DOORDROP.

Pagination still uses the configured screen length. A DOOR32 caller can
therefore have a page length of 23 and an assumed height of 25. An explicit
23 rows gives a supplied height of 23. Changing the page length during
play does not resize the terminal or the virtual screen. A supplied
dimension is a report from the application or BBS, which can differ from
the actual terminal size.

For full-screen layout, use `g.Fits(80, 24)` on the geometry
snapshot. An assumed 80×25 screen can fit this rectangle even when the
terminal snapshot uses 23 rows for paging. Both dimensions must be positive.

## Return value

A Geometry with Columns, Rows, PageLength and three SizeSource values (SizeAssumed, SizeSupplied or SizeDetected).
Read ColumnSource, RowSource and PageSource independently.

## Errors

Normal session ownership and lifetime checks apply. Failure to detect a size selects a fallback.

## Example

```go
g, err := d.Geometry()
if err != nil { return err }
if g.Rows >= 24 { return d.Println("Tall display") }
```

## See also

[Configured dimensions](Door-Terminal.md)
