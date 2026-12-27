# `Door::writeback_info` (Rust)

Identify a failed BBS update after explicit shutdown or carrier loss.

## Synopsis

```rust
pub fn writeback_info(&self) -> Option<crate::WritebackInfo>
```

Related types · [`WritebackInfo`](types.md#writebackinfo) · [`writeback_info`](types.md#writeback_info)

## Description

The synchronous method returns an owned [WritebackInfo](types.md#writebackinfo).
Use `opendoors::writeback_info()` after the door has been consumed.

## Return value

The query gives `None` until accounting finishes, including in
the exit hook. A completed result contains the same code as
[writeback_error](Door-writeback_error.md). Zero includes skipped updates.
The category distinguishes a missing or changed host record from other
I/O errors. The path identifies the affected file, which can be the primary
even when writing a companion. The system error is the C runtime errno
when available.

## Errors

Keep the shutdown reason and the writeback diagnostic separately.
A disconnect can coincide with a failed return.

## Example

After a session-ending operation or explicit shutdown,
check both outcomes independently.

```rust
if let Some(session) = opendoors::exit_info() {
    if session.reason == opendoors::ExitReason::CarrierLost {
        eprintln!("Caller disconnected");
    }
}

if let Some(info) = opendoors::writeback_info() {
    if info.code != 0 {
        eprintln!("{:?} failed with {:?} (native {}, errno {:?})",
                  info.path, info.issue, info.code, info.system_error);
    }
}
```

## See also

[Native accounting result](../api/od_get_writeback_info.md)
