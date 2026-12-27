# `DoorBuilder::drop_file_writeback` (Rust)

Let OpenDoors update drop files on exit, including automatic shutdown.

## Synopsis

```rust
pub fn drop_file_writeback(self, enabled: bool) -> Self
```

## Description

Writeback is enabled by default. Pass `false` to leave primary and companion
files untouched on exit, including disconnect and timeout. The exit snapshot still includes restored minutes. The application owns any BBS updates.

## Return value

The updated builder. The last choice wins.

## Errors

This setting is infallible.

## Example

```rust
let builder = opendoors::Door::builder().drop_file_writeback(false);
```

## See also

[Startup policy](../../guides/launcher-options.md#startup-policy)
