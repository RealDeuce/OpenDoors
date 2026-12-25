# `Door.SetSilent` (Go)

Change silent mode for the active session.

## Synopsis

```go
func (d *Door) SetSilent(silent bool) error
```

## Description

Enable silent mode to suppress subsequent local presentation and operator
commands that honor the flag. Caller communication continues. Clearing the
flag does not create a display omitted at startup or repeat the name prompt.

## Return value

Returns `nil` on success.

## Errors

Returns `ErrSessionEnded` after shutdown.

## Example

```go
if err := d.SetSilent(true); err != nil {
    return err
}
```

## See also

[`Door.Poll`](Door-Poll.md), [`od_set_silent()`](../api/od_set_silent.md)
