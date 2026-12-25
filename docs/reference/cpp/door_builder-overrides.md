# `door_builder::overrides` (C++20)

Set application overrides for startup.

## Synopsis

```cpp
door_builder& overrides(launch_overrides values);
```

## Description

These fields take precedence over [portable options](../../guides/launcher-options.md)
and drop-file settings. Each call replaces the previous override record.
Omitted fields inherit the launcher settings.

`launch_overrides` has optional fields `username`, `location`, `bbs_name`,
`drop`, `node`, `security`, `columns`, `rows`, `time_left`, `max_time`, `graphics`, `silent`,
`charset`, `fallback`, `handle` and `socket`. The `local` flag defaults to
false. Use `std::chrono::minutes` for time values.

`columns` and `rows` independently set the reported terminal dimensions.
Each takes an integer from 1 through 65535.

`graphics` takes a `graphics_mode` of `off`, `ansi`, `avatar` or `rip`.
Each [mode](../../guides/launcher-options.md#graphics-modes) selects all
three terminal flags. Omit it to inherit the launcher's settings.

## Return value

A reference to the builder.

## Errors

Startup rejects invalid ranges and conflicting connections. A local caller
file may accompany node zero. A socket or serial handle changes node zero to node one.

## Example

```cpp
opendoors::launch_overrides values;
values.security = 0;
auto builder = opendoors::door::builder().overrides(values);
```

## See also

[`door_builder::parse_args`](door_builder-parse_args.md)
