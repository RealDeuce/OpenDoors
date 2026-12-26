# `Door::geometry` (Rust)

Read terminal size and page length with their sources.

## Synopsis

```rust
pub fn geometry(&mut self) -> Result<Geometry>
```

Related type · [`Geometry`](types.md#geometry)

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

For full-screen layout, use `g.fits(80, 24)` on the geometry
snapshot. An assumed 80×25 screen can fit this rectangle even when the
terminal snapshot uses 23 rows for paging. Both dimensions must be positive.

## Return value

A Geometry with columns, rows, page_length and three SizeSource values.
Read column_source, row_source and page_source independently.

## Errors

Normal session ownership and lifetime checks apply. Failure to detect a size selects a fallback.

## Example

```rust
let g = d.geometry()?;
if g.rows >= 24 { d.println("Tall display")?; }
```

## See also

[Configured dimensions](Door-terminal.md)
