# `AsyncDoor::set_door_messages` (Rust)

Customize the runtime warning and expiry text.

## Synopsis

```rust
pub async fn set_door_messages(&mut self, warning: Option<&str>, expiry: Option<&str>) -> Result<()>
```

Related type · [`AsyncDoor`](types.md#asyncdoor)

## Description

OpenDoors copies both strings, each limited to 255 CP437 bytes with
no embedded NUL. Supply literal text, including any desired line breaks.
Percent signs are ordinary text. Use a missing value to restore the
corresponding default and an empty string for no visible text.
Both messages remain in effect across changes of the runtime limit.

During input and operator paging the kernel delivers the message through
the usual time notification path. An installed time callback replaces
default display. Keep OpenDoors calls out of the callback. Host and
inactivity messages are independent.

## Return value

Ok on success.

## Errors

Errors from the owner are returned to the awaiting task.

## Example

```rust
door.set_door_messages(Some("\r\nFive minutes!\r\n"), None).await?;
```

## See also

[Door allowances](../api/od_set_door_time_limit.md), [Session deadline example](../../guides/common-tasks.md#set-a-session-deadline)
