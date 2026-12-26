# `Door::writeback_error` (Rust)

Check the drop-file result after explicit or automatic shutdown.

## Synopsis

```rust
pub fn writeback_error(&self) -> Option<i32>
pub fn writeback_error() -> Option<i32> // opendoors::writeback_error
```

Related type · [`writeback_error`](types.md#writeback_error)

## Description

Read this separately from the [shutdown reason](Door-exit_info.md). A caller can
disconnect and a host update can fail during the same shutdown.
The synchronous query is also available as `opendoors::writeback_error()` after the door has been consumed.

## Return value

Returns `None` until the return phase completes, including inside the exit
hook. Once ready, zero means no writeback failure was reported. This
includes read-only formats and disabled writeback. A positive value is
a [native error number](../constants/errors.md).

## Errors

The query itself cannot fail. Continue to check normal shutdown errors.

## Example

```rust
if let Some(code) = opendoors::writeback_error() {
    if code != 0 {
        eprintln!("Drop-file error {code}");
    }
}
```

## See also

[Native writeback result](../api/od_get_writeback_error.md)
