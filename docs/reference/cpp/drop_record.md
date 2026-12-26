# `drop_record` (C++20)

Validate a caller file without starting a session or adopting a handle.

## Synopsis

```cpp
explicit drop_record(std::string_view filename, drop_format expected = drop_format::none);
static drop_record detect(std::string_view path, drop_format expected = drop_format::none);
static drop_record read(std::string_view path, drop_format format);
static drop_record find(std::string_view directory, std::span<const drop_format> order);
static drop_record find(std::string_view directory, std::initializer_list<drop_format> order);
```

## Description

Search considers only recognized filenames. The first format with a
match wins. A duplicate, malformed record or read error stops the search
even if a later format has a usable file. An explicit read accepts any
basename and validates the requested layout. A nonstandard DORINFO
filename supplies no node.

Inspection preserves the original spelling, encoded bytes and account
identifier before clipping or case changes. The connection and endpoint
describe the source file before session overrides. See [Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller). Use `name_bytes` and `alias_bytes` for the original bytes. The decoded `name` and `alias` are UTF-8.

## Return value

Copies share the saved record. Public fields are copies.

## Errors

The constructor reports `errc::invalid_argument` for invalid records.
The named factories throw `drop_error`, derived from `error`. Its
`kind()` returns `drop_issue::missing`, `ambiguous`, `mismatch`,
`invalid` or `io`. Read `operation()` for the diagnostic.

## Example

```cpp
opendoors::drop_record caller("DOOR32.SYS", opendoors::drop_format::door32);
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller), [door_builder::open_from](door_builder-open_from.md)
