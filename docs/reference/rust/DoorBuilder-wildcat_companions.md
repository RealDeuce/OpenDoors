# `DoorBuilder::wildcat_companions` (Rust)

Read SYSINFO.DAT or USERINFO.DAT alongside a complete Wildcat-style DOOR.SYS.

## Synopsis

```rust
pub fn wildcat_companions(self, enabled: bool) -> Self
```

## Description

Pass `false` to disable automatic Wildcat companions. Read and update the primary DOOR.SYS normally. This applies to both direct and saved startup.

## Return value

The updated builder. The last choice wins.

## Errors

This setting is infallible.

## Example

```rust
let builder = opendoors::Door::builder().wildcat_companions(false);
```

## See also

[Startup policy](../../guides/launcher-options.md#startup-policy)
