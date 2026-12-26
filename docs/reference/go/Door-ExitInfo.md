# `Door.ExitInfo` (Go)

Read the saved shutdown snapshot.

## Synopsis

```go
func (d *Door) ExitInfo() (ExitInfo, bool)
func LastExitInfo() (ExitInfo, bool)
```

## Description

Use `opendoors.LastExitInfo()` inside `BeforeExit` or after `Run` returns.
Neither accessor takes the session lock. The fields are `Reason` (an
`ExitReason`), `ErrorLevel`, `Hangup`, `MinutesRemaining`, `ANSI` and `RIP`.
The causes are `ReasonExplicit`, `ReasonCarrierLost`, `ReasonHangup`,
`ReasonTimeExpired`, `ReasonInactivity`, `ReasonReturnToBBS` and `ReasonDoorLimit`.

The [snapshot](../types.md#todexitinfo) records the cause separately from
the requested errorlevel. It captures remaining minutes after restoring
withheld time and the session graphics flags before exit hooks or drop-file
restoration. The hangup flag records a disconnect request. Carrier loss alone
does not set it.

## Return value

Returns a zero value and `false` until shutdown starts. The snapshot remains available after cleanup. The second result is then `true`.

## Errors

Reading the saved value cannot fail and does not reenter the session.

## Example

```go
if info, ok := opendoors.LastExitInfo(); ok {
    fmt.Println(info.Reason, info.MinutesRemaining)
}
```

## See also

[Writeback result](Door-WritebackError.md)

[`Door.Poll`](Door-Poll.md), [`od_get_exit_info()`](../api/od_get_exit_info.md)
