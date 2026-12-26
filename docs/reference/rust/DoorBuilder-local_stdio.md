# `DoorBuilder::local_stdio` (Rust)

Classify existing Unix standard I/O as local while retaining caller data and the stream.

## Synopsis

```rust
pub fn local_stdio(self, enabled: bool) -> Self
```

## Description

Unix only. Pass `true` to opt in. Treat an existing Unix stdio connection as local before registering the session. Keep its stream, numbered port, node and caller. EOF no longer implies carrier loss. A Unix inherited non-socket descriptor (including DOOR32 type 1) remains open and caller-owned. Forced ports, sockets, Telnet and other platforms are incompatible.

## Return value

The updated builder. The last choice wins.

## Errors

A conflicting connection can fail during native startup.

## Example

```rust
let builder = opendoors::Door::builder().local_stdio(true);
```

## See also

[Startup policy](../../guides/launcher-options.md#startup-policy)
