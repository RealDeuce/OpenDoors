# `drop_record` (C++20)

Validate a caller file without starting a session or adopting a handle.

## Synopsis

```cpp
drop_source source() const;
explicit drop_record(std::string_view filename, drop_format expected = drop_format::none);
static drop_record detect(std::string_view path, drop_format expected = drop_format::none);
static drop_record read(std::string_view path, drop_format format);
static drop_record find(std::string_view directory, std::span<const drop_format> order);
static drop_record find(std::string_view directory, std::initializer_list<drop_format> order);
static drop_record detect(std::string_view path, drop_format expected, drop_options options);
static drop_record read(std::string_view path, drop_format format, drop_options options);
static drop_record find(std::string_view directory, std::span<const drop_format> order, drop_options options);
static drop_record find(std::string_view directory, std::initializer_list<drop_format> order, drop_options options);
drop_transport transport() const;
std::optional<std::uintptr_t> handle() const;
std::optional<std::uint32_t> baud_rate() const;
```

## Description

DOOR32 inspection validates the first eleven lines. Trailing lines
must still fit the text reader's limits of 64 lines and 254 bytes per
line. By default the account must be a decimal number. Opting in permits
only an empty field as an alternative. The original ID and number stay
empty, distinct from `"0"`. The legacy session projects both to numeric zero. Pass a final `drop_options` argument with `.allow_blank_account = true` to `detect`, `read` or `find` to opt in.

Search ranks recognized filenames by the first matching format.
GAP, Wildcat and DoorWay share DOOR.SYS. The first of those formats
in the list ranks the filename. The parsed layout can match any
requested format. For example, requesting GAP then Wildcat accepts
a Wildcat file. Requesting only GAP rejects it. A duplicate at the
winning rank, malformed record or read error stops the search. An explicit read accepts any
basename and validates the requested layout. A nonstandard DORINFO
filename supplies no node.

Inspection preserves the original spelling, encoded bytes and account
identifier before clipping or case changes. The connection and endpoint
describe the source file before session overrides. See [Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller). Use `name_bytes` and `alias_bytes` for the original bytes. The decoded `name` and `alias` are UTF-8.

## Return value

Copies share the saved record. The [transport](../api/od_get_dropfile_transport.md)
accessors always read this record. Test for a present handle or baud rate
before using its value. A local placeholder and a COM port both yield
an empty handle. Public fields are copies.

`source()` returns an owning `drop_source` with const members and optional values for absent fields.

The snapshot uses the saved record even after the file has been removed.
Editing copies of the public fields has no effect on startup. Use launch
overrides to request changes. Preserve original units when interpreting
[source values](../types.md#toddropsource).

## Errors

The constructor reports `errc::invalid_argument` for invalid records.
Preliminary path validation can throw the base `error` directly.
For inspection failures the named factories throw `drop_error`, derived from `error`. Its
`kind()` returns `drop_issue::missing`, `ambiguous`, `mismatch`,
`invalid` or `io`. Read `operation()` for the diagnostic.

## Example

```cpp
opendoors::drop_record caller("DOOR32.SYS", opendoors::drop_format::door32);
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller), [door_builder::open_from](door_builder-open_from.md)
