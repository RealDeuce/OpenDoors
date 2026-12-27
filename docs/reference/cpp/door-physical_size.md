# `door::physical_size` (C++20)

Measure the local output console.

## Synopsis

```cpp
std::optional<std::pair<unsigned short, unsigned short>> door::physical_size() const;
```

## Description

The free function `opendoors::physical_size()` also works before startup.
It returns the same optional column and row pair.

Read columns and rows from the current standard output terminal, even
during a remote session or when a drop file supplied larger dimensions.
This leaves the caller geometry, overrides and page length unchanged.
A redirected output stream, an unknown dimension or a platform without
a console size probe (including DOS) gives no measurement.

## Return value

Columns and rows, or an empty optional.

## Errors

Session errors throw `error`.

## Example

```cpp
if (auto size = d.physical_size(); size && size->second < 24) return;
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
