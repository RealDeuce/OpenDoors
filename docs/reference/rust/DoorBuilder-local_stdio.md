# `DoorBuilder::local_stdio` (Rust)

Classify existing Unix standard I/O as local while retaining caller data and the stream.

## Synopsis

```rust
pub fn local_stdio(self, enabled: bool) -> Self
```

## Description

Unix only. Pass `true` to opt in. Treat an existing Unix stdio connection as local before registering the session. Keep its stream, numbered port, node and caller. EOF leaves the session active unless you request [disconnect on EOF](DoorBuilder-disconnect_on_eof.md). Inherited descriptors remain open and caller-owned. A DOOR32 type-1 endpoint may be a raw stream socket when the file supplies the connection. Forced ports, explicit socket overrides, Telnet and other platforms are incompatible.

## Return value

The updated builder. The last choice wins.

## Errors

Known conflicts, including a saved Telnet record, return
`Error::InvalidParameter` before native initialization. A path may
change or fail inspection. A conflict first detected during native
startup can still terminate the process.

## Example

```rust
let builder = opendoors::Door::builder().local_stdio(true);
```

## See also

[Startup policy](../../guides/launcher-options.md#startup-policy)
