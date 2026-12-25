# `DoorBuilder::overrides` (Rust)

Set application overrides for startup.

## Synopsis

```rust
pub fn overrides(self, values: LaunchOverrides) -> Self
```

Related type · [`LaunchOverrides`](types.md#launchoverrides)

## Description

These fields take precedence over [portable options](../../guides/launcher-options.md)
and drop-file settings. Each call replaces the previous override record.
Omitted fields inherit the launcher settings.

Start with [`LaunchOverrides::default()`](types.md#launchoverrides).
Supply a connected `TcpStream` or an open duplex `File` for an explicit
connection. The builder takes ownership of either resource.

## Return value

The updated builder.

## Errors

Startup rejects invalid ranges and conflicting connections. A local caller
file may accompany node zero. A socket or serial handle changes node zero to node one.

## Example

```rust
let mut values = opendoors::LaunchOverrides::default();
values.security = Some(0);
let builder = opendoors::Door::builder().overrides(values);
```

## See also

[`DoorBuilder::args`](DoorBuilder-args.md)
