# `od_physical_size()`

Measure the local output console.

## Synopsis

```c
BOOL od_physical_size(WORD *columns, WORD *rows);
```

## Description

Read columns and rows from the current standard output terminal, even
during a remote session or when a drop file supplied larger dimensions.
This leaves the caller geometry, overrides and page length unchanged.
A redirected output stream, an unknown dimension or a platform without
a console size probe (including DOS) gives no measurement.

## Return value

True if both output words are available. On detection failure both are zero.

## Errors

Pass two non-null pointers. The query can run before initialization.

## Example

```c
WORD w, h;
if(od_physical_size(&w, &h) && h < 24) return;
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
