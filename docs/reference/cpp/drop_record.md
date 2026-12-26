# `drop_record` (C++20)

Validate a caller file without starting a session or adopting a handle.

## Synopsis

```cpp
explicit drop_record(std::string_view filename, drop_format expected = drop_format::none);
```

## Description

Inspection preserves the original spelling, encoded bytes and account
identifier before clipping or case changes. The connection and endpoint
describe the source file before session overrides. See [Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller). Use `name_bytes` and `alias_bytes` for the original bytes. The decoded `name` and `alias` are UTF-8.

## Return value

Copies share the saved record. Public fields are copies.

## Errors

Invalid or mismatched input throws error with errc::invalid_argument.

## Example

```cpp
opendoors::drop_record caller("DOOR32.SYS", opendoors::drop_format::door32);
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller), [door_builder::open_from](door_builder-open_from.md)
