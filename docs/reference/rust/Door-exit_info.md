# `Door::exit_info` (Rust)

Read the saved shutdown snapshot.

## Synopsis

```rust
pub fn exit_info(&self) -> Option<ExitInfo>
pub fn exit_info() -> Option<ExitInfo> // opendoors::exit_info
```

Related types · [`ExitInfo`](types.md#exitinfo) · [`exit_info`](types.md#exit_info)

## Description

Call the method after `Error::SessionEnded`. Use the free function
`opendoors::exit_info()` in a `before_exit` hook or after `finish`, `hangup`
or `shutdown` consumes the door. Both return the same saved copy.
See [`ExitReason`](types.md#exitreason) for the possible causes.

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
if let Some(info) = opendoors::exit_info() {
    if info.reason == opendoors::ExitReason::CarrierLost {
        eprintln!("Caller disconnected with {} minutes left", info.minutes_remaining);
    }
}
```

## See also

[Writeback result](Door-writeback_error.md)

[`Door::poll`](Door-poll.md), [`od_get_exit_info()`](../api/od_get_exit_info.md)
