# `DoorBuilder::eof_policy` (Rust)

Choose automatic disconnect on Unix stdio EOF.

## Synopsis

```rust
pub fn eof_policy(self, policy: EofPolicy) -> Self
```

Related type · [`EofPolicy`](types.md#eofpolicy)

## Description

On Unix stdio, disconnect after EOF once the input queue and decoder are empty. This applies even in local mode or with carrier detection disabled. It leaves modem detection, session classification and descriptor ownership unchanged. Pass `EofPolicy::ConnectionDefault` for the default behavior. Local sessions keep running and remote sessions follow carrier detection.

## Return value

The updated builder. The last choice wins.

## Errors

This option cannot fail. The method is available on Unix only.

## Example

```rust
let builder = opendoors::Door::builder().local_stdio(true).eof_policy(opendoors::EofPolicy::Disconnect);
```

## See also

[Local stream classification](DoorBuilder-local_stdio.md)
