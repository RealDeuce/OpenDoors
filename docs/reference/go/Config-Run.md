# `Config.Run` (Go)

Open the session, call the application and return to the BBS.

## Synopsis

```go
func (cfg Config) Run(fn func(*Door) error) error
```

## Description

For native launcher options, advanced settings and callbacks, use
[Config.RunWith](capabilities.md#startup-and-live-settings).

Use one session per process. Validation precedes the native initialization claim.
After that claim, even failed startup uses the only attempt. Some fatal V6 startup
errors exit the process directly. `fn` runs on a pinned OS thread. Only this callback
goroutine may use the supplied door, including writers and streams. Door copies share
state. Return errors to `Run`. A panic unwinds through cleanup, but `os.Exit` and
`log.Fatal` skip deferred functions.

## Return value

`nil` when startup, the callback and shutdown succeed. Unless already closed, `Run`
returns the caller to the BBS. Use `Hangup` inside the callback to disconnect.

## Errors

A nil callback gives `ErrInvalidParameter`. A used claim gives
`ErrAlreadyInitialized`. Setup failures after the claim and before the callback match
`ErrInitialization` and their cause. Application and cleanup errors can be joined. Use
`errors.Is` and `errors.As` rather than comparing the returned error directly.

## Example

Use this in a function returning `error`.

```go
cfg := opendoors.Config{Program: "Quiz", Local: true, Silent: true}
return cfg.Run(func(d *opendoors.Door) error {
    user, err := d.User()
    if err != nil {
        return err
    }
    return d.Printf("Welcome, %s!\n", user.Name)
})
```

## See also

[`Config.Validate`](Config-Validate.md),
[`Door.Hangup`](Door-Hangup.md),
[`Door.Poll`](Door-Poll.md),
[`OpError.Unwrap`](OpError-Unwrap.md),
[`od_init`](../api/od_init.md),
[`od_exit`](../api/od_exit.md),
[Go errors](index.md#errors)
