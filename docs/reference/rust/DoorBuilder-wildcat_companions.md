# `DoorBuilder::wildcat_companions` (Rust)

Read SYSINFO.DAT or USERINFO.DAT alongside a directly opened DOOR.SYS.

## Synopsis

```rust
pub fn wildcat_companions(self, enabled: bool) -> Self
```

## Description

Pass `false` to opt in. Ignore automatic Wildcat companions. Read and update the primary DOOR.SYS normally. Opening a saved inspection result already skips companion discovery.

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
