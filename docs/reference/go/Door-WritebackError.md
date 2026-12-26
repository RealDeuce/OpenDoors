# `Door.WritebackError` (Go)

Check the drop-file result after explicit or automatic shutdown.

## Synopsis

```go
func (d *Door) WritebackError() (int, bool)
func LastWritebackError() (int, bool)
```

## Description

Read this separately from the [shutdown reason](Door-ExitInfo.md). A caller can
disconnect and a host update can fail during the same shutdown.
The second result becomes true when ready. Use `LastWritebackError` after `Run` returns.

## Return value

Returns `(0, false)` until the return phase completes, including inside the exit
hook. Once ready, zero means no writeback failure was reported. This
includes read-only formats and disabled writeback. A positive value is
a [native error number](../constants/errors.md).

## Errors

The query itself cannot fail. Continue to check normal shutdown errors.

## Example

```go
if code, ready := opendoors.LastWritebackError(); ready && code != 0 {
    fmt.Println("Drop-file error", code)
}
```

## See also

[Native writeback result](../api/od_get_writeback_error.md)
