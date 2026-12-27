# `AsyncDoor::writeback_info` (Rust)

Identify a failed BBS update after explicit shutdown or carrier loss.

## Synopsis

```rust
pub fn writeback_info(&self) -> Option<crate::WritebackInfo>
```

Related types · [`AsyncDoor`](types.md#asyncdoor) · [`WritebackInfo`](types.md#writebackinfo) · [`writeback_info`](types.md#writeback_info)

## Description

The synchronous method returns an owned [WritebackInfo](types.md#writebackinfo).
Use `opendoors::writeback_info()` after the door has been consumed.

## Return value

The query gives `None` until accounting finishes, including in
the exit hook. A completed result contains the same code as
[writeback_error](AsyncDoor-writeback_error.md). Zero includes skipped updates.
The category distinguishes a missing or changed host record from other
I/O errors. The path identifies the affected file, which can be the primary
even when writing a companion. The system error is the C runtime errno
when available.

## Errors

Keep the shutdown reason and the writeback diagnostic separately.
A disconnect can coincide with a failed return.

## Example

```rust
if let Some(info) = opendoors::writeback_info() {
    if info.code != 0 {
        eprintln!("{:?} failed with {:?}", info.path, info.issue);
    }
}
```

See the [combined shutdown example](Door-writeback_info.md#example)
to log both carrier loss and an accounting failure.

## See also

[Native accounting result](../api/od_get_writeback_info.md)
