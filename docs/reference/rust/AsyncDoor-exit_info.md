# `AsyncDoor::exit_info` (Rust)

Read the saved shutdown snapshot.

## Synopsis

```rust
pub fn exit_info(&self) -> Option<ExitInfo>
```

Related types · [`AsyncDoor`](types.md#asyncdoor) · [`ExitInfo`](types.md#exitinfo) · [`exit_info`](types.md#exit_info)

## Description

This synchronous method reads the saved copy without scheduling work.
It still works after the worker reports `Error::SessionEnded`. Once the door
has been consumed, use [`opendoors::exit_info()`](Door-exit_info.md).

The [snapshot](../types.md#todexitinfo) records the cause separately from
the requested errorlevel. It captures remaining minutes after restoring
withheld time and the session graphics flags before exit hooks or drop-file
restoration. The hangup flag records a disconnect request. Carrier loss alone
does not set it.

## Return value

Returns `None` until shutdown starts. The snapshot remains available after cleanup.

## Errors

Reading the saved value cannot fail and does not reenter the session.

## Example

```rust
if let Some(info) = door.exit_info() {
    eprintln!("{:?}", info.reason);
}
```

## See also

[Writeback result](AsyncDoor-writeback_error.md)

[`AsyncDoor::poll`](AsyncDoor-poll.md), [`od_get_exit_info()`](../api/od_get_exit_info.md)
