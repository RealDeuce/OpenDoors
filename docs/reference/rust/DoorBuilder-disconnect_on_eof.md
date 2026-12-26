# `DoorBuilder::disconnect_on_eof` (Rust)

Choose automatic disconnect on Unix stdio EOF.

## Synopsis

```rust
pub fn disconnect_on_eof(self, enabled: bool) -> Self
```

## Description

This is a convenience alias. Prefer [eof_policy](DoorBuilder-eof_policy.md)
with `EofPolicy::Disconnect` or `EofPolicy::ConnectionDefault`.

On Unix stdio, disconnect after EOF once the input queue and decoder are empty. This applies even in local mode or with carrier detection disabled. It leaves modem detection, session classification and descriptor ownership unchanged. Pass `false` for the default behavior. Local sessions keep running and remote sessions follow carrier detection.

## Return value

The updated builder. The last choice wins.

## Errors

This option cannot fail. The method is available on Unix only.

## Example

```rust
let builder = opendoors::Door::builder().local_stdio(true).disconnect_on_eof(true);
```

## See also

[Local stream classification](DoorBuilder-local_stdio.md)
