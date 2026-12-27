# `Door::clear_door_deadline` (Rust)

Remove the runtime limit.

## Synopsis

```rust
pub fn clear_door_deadline(&mut self) -> Result<()>
```

## Description

Clears the relative or absolute runtime deadline and its pending
warning. This leaves the BBS balance, startup cap, host cutoff and
configured door messages alone.

## Return value

Ok on success.

## Errors

Invalid arguments or session end return an error.

## Example

```rust
door.clear_door_deadline()?;
```

## See also

[Door allowances](../api/od_set_door_time_limit.md), [Session deadline example](../../guides/common-tasks.md#set-a-session-deadline)
