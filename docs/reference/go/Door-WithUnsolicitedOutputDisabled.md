# `Door.WithUnsolicitedOutputDisabled` (Go)

Defer unsolicited output during a protocol exchange.

## Synopsis

```go
func (d *Door) WithUnsolicitedOutputDisabled(work func() error) (err error)
```

## Description

Keep suppression in effect from the first protocol byte through the final reply,
including retries. Warnings, chat and shell requests are deferred. Explicit writes,
callbacks, carrier detection, idle checks and session limits remain active. Restoring
output can dispatch pending work and end the session.

The callback can perform door I/O and nest another scope. Deferred restoration runs on
return or panic and is skipped if the session already ended.

## Return value

The callback error, the restoration error, a join of both, or nil on success.

## Errors

Nil work returns `ErrInvalidParameter`. If suppression fails, the callback is skipped.
Use `errors.Is` on joined failures.

## Example

Send one acknowledgment on a remote protocol connection. A failed write ends this
exchange.

```go
return d.WithUnsolicitedOutputDisabled(func() error {
    _, err := d.WriteRaw([]byte{6}, time.Second)
    return err
})
```

## See also

[`Door.WriteRaw`](Door-WriteRaw.md),
[`Door.ReadRaw`](Door-ReadRaw.md),
[`Door.ResetInactivity`](Door-ResetInactivity.md),
[`od_enable_unsolicited_output`](../api/od_enable_unsolicited_output.md),
[Go errors](index.md#errors)
