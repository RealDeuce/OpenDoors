# `Door::set_door_deadline` (Rust)

Replace the runtime allowance with an absolute session deadline.

## Synopsis

```rust
pub fn set_door_deadline(&mut self, deadline: Duration, warning: Duration) -> Result<()>
```

## Description

Use the [session clock](../api/od_get_time.md). Seconds must fit an
unsigned 32-bit value and the fractional part is 0 through 999 milliseconds.
Bindings round finer durations up to milliseconds. The warning threshold
is in whole seconds. Zero disables the warning. If already inside the
warning window, the next kernel check warns once.

A reached deadline, including time zero, runs the kernel immediately.
Returning sessions can then read the shutdown snapshot. To remove the
limit use [clear](../api/od_clear_door_deadline.md).

## Return value

Ok on success.

## Errors

Invalid arguments or session end return an error.

## Example

```rust
door.set_door_deadline(Duration::from_secs(301), Duration::from_secs(300))?;
```

## See also

[Door allowances](../api/od_set_door_time_limit.md), [Session deadline example](../../guides/common-tasks.md#set-a-session-deadline)
