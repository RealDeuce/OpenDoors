# `DoorBuilder::initial_rip_clear` (Rust)

Clear the RIP screen at startup when RIP is active.

## Synopsis

```rust
pub fn initial_rip_clear(self, enabled: bool) -> Self
```

## Description

Pass `false` to opt in. Skip only the initial RIP screen clear. Detection, reported capabilities and subsequent output remain enabled.

## Return value

The updated builder. The last choice wins.

## Errors

This setting is infallible.

## Example

```rust
let builder = opendoors::Door::builder().initial_rip_clear(false);
```

## See also

[Startup policy](../../guides/launcher-options.md#startup-policy)
