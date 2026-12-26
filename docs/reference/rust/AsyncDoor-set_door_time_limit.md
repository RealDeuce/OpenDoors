# `AsyncDoor::set_door_time_limit` (Rust)

Start, replace or clear a runtime door allowance.

## Synopsis

```rust
pub async fn set_door_time_limit(&mut self, limit: Duration, warning: Duration) -> Result<()>
```

Related type · [`AsyncDoor`](types.md#asyncdoor)

## Description

Start a fresh allowance measured from this call. Pass zero to clear it.
A positive warning requests one notification when that many seconds or
fewer remain. Both durations must be whole seconds from 0 to 4294967295.

The kernel checks the limit during input and paging. On expiry the
[shutdown snapshot](../api/od_get_exit_info.md) records `ExitReason::DoorLimit`.
The BBS balance continues to count down normally. An earlier host deadline
still wins.

## Return value

Returns `Ok(())` on success.

## Errors

An invalid duration returns `Error::InvalidParameter`.

## Example

```rust
door.set_door_time_limit(Duration::from_secs(1200), Duration::from_secs(300)).await?;
```

## See also

[`AsyncDoor::poll`](AsyncDoor-poll.md), [`od_set_door_time_limit()`](../api/od_set_door_time_limit.md)
