# `Door.physical_size` (Python)

Measure the local output console.

## Synopsis

```python
door.physical_size  # tuple[int, int] | None
```

## Description

Read columns and rows from the current standard output terminal, even
during a remote session or when a drop file supplied larger dimensions.
This leaves the caller geometry, overrides and page length unchanged.
A redirected output stream, an unknown dimension or a platform without
a console size probe (including DOS) gives no measurement.

## Return value

A pair of columns and rows or `None`.

## Errors

An inactive session raises an exception.

## Example

```python
size = door.physical_size
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
