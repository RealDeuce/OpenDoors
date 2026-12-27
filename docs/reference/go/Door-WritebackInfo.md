# `Door.WritebackInfo` (Go)

Identify a failed BBS update after explicit shutdown or carrier loss.

## Synopsis

```go
func (d *Door) WritebackInfo() (WritebackInfo, bool)
func LastWritebackInfo() (WritebackInfo, bool)
```

## Description

`WritebackInfo` contains `Code int`, `Issue WritebackIssue` (`WritebackOK`,
`WritebackStale`, `WritebackIO`), `Path string` and `SystemError int`.
An empty path or zero system error means unavailable. Use `LastWritebackInfo`
after `Run` returns.

## Return value

The query gives a false second result until accounting finishes, including in
the exit hook. A completed result contains the same code as
[WritebackError](Door-WritebackError.md). Zero includes skipped updates.
The category distinguishes a missing or changed host record from other
I/O errors. The path identifies the affected file, which can be the primary
even when writing a companion. The system error is the C runtime errno
when available.

## Errors

Keep the shutdown reason and the writeback diagnostic separately.
A disconnect can coincide with a failed return.

## Example

When `Run` returns, check both outcomes before handling its error.

```go
if session, ok := opendoors.LastExitInfo(); ok && session.Reason == opendoors.ReasonCarrierLost {
    fmt.Fprintln(os.Stderr, "Caller disconnected")
}
if info, ready := opendoors.LastWritebackInfo(); ready && info.Code != 0 {
    fmt.Fprintln(os.Stderr, info.Path, info.Issue, info.Code, info.SystemError)
}
```

## See also

[Native accounting result](../api/od_get_writeback_info.md)
