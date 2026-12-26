# `od_get_geometry()`

Read terminal size and page length with their sources.

## Synopsis

```c
BOOL od_get_geometry(tODGeometry *result);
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

## Return value

True after filling [tODGeometry](../types.md#todgeometry).
Read column_source, row_source and page_source independently.

## Errors

False outside a live session or for a null output pointer.

## Example

```c
tODGeometry g;
if(od_get_geometry(&g) && g.rows >= 24) od_disp_str("Tall display");
```

## See also

[Configured dimensions](od_terminal_fits.md)
