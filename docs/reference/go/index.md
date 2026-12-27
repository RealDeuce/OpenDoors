# Go API reference

[6.5.0 porting guide and five-language API table](../../guides/porting-6.5.md)

[Go guide](../../guides/go.md) · [Display and input](terminal.md) · [Binary I/O and services](services.md)

Import `"github.com/RealDeuce/OpenDoors/v6/go/opendoors"`. Configure a
[`Config`](#config) or [`ConfigEx`](#configex) value and work with the `*Door` supplied to your callback.
New examples import the package as `od`. The examples omit imports and run inside a function returning `error`.
In session examples, `d` is the argument to the [`Config.Run`](Config-Run.md)
callback.

See [Session settings, editors and operator display](capabilities.md) for
the native launcher, live records, windows, menus, bitmap graphics,
absolute deadlines, reservations, operator callbacks and child programs.

| Task | Start here |
| --- | --- |
| Configure the launcher or read a custom keyword | [RunWith](Config-RunWith.md) and [callbacks](callbacks.md#launcher-hooks) |
| Inspect or customize a record | [Settings](Door-Settings.md), [UpdateSettings](Door-UpdateSettings.md) and the [field reference](settings.md) |
| Edit a message or form | [EditText](Door-EditText.md), [EditTextCP437](Door-EditTextCP437.md), [EditField](Door-EditField.md) and [Popup](Door-Popup.md) |
| Work with a screen region | [WithWindow](Door-WithWindow.md) and [ReadCells](Door-ReadCells.md) |
| Draw in the operator window | [WithBitmap](Door-WithBitmap.md) and [console personalities](callbacks.md#console-personalities) |
| Share a deadline across calls | [Elapsed](Door-Elapsed.md), [ReadEventUntil](Door-ReadEventUntil.md) and [Reservation.WaitUntil](Reservation-WaitUntil.md) |
| Execute a child | [RunProgram](Door-RunProgram.md), [StartProgram](Door-StartProgram.md) and [RunCommand](Door-RunCommand.md) |

## Config

The zero value uses native launcher discovery. The fields below are
exported. A `time.Duration` of zero has the meaning shown for each setting.

| Field | Type | Meaning |
| --- | --- | --- |
| `Program`, `Version` | `string` | Up to 39 CP437 bytes each. A version requires a program name. |
| `Local`, `Silent` | `bool` | Run locally (default node 0), or suppress the name prompt and request silent presentation. |
| `DropFile` | `string` | File or directory. `Local: true` ignores this default. Otherwise `BBSDEV_DRP` takes precedence. |
| `Node` | `uint16` | Default node, zero for launcher selection. |
| `MaxTime` | `time.Duration` | Whole minutes through 24 hours. Zero removes the cap. |
| `Inactivity` | `*Inactivity` | Initial idle policy. `nil` keeps native defaults. |
| `Encoding` | `Encoding` | [`DefaultEncoding`](Config-Run.md#local-encoding) follows the Unix locale in local mode. Set `CP437` or `UTF8` to choose explicitly. A BBSDEV drop file supplies its own encoding. |
| `EncodingErrors` | `EncodingErrors` | `Strict` (default) or `Replace`. |
| `TelnetBinary` | `TelnetBinary` | `BinaryDefault`, `BinaryNone`, `BinaryReceive`, `BinaryTransmit` or `BinaryBoth`. |
| `LogFile`, `Registry` | `string` | Activity log (79 bytes maximum) and shared registry paths. |
| `Notifications` | `bool` | Queue [notifications](services.md#notifications) and take over warning display. |

Avoid embedded NULs. Windows paths must be ASCII.

## ConfigEx

`ConfigEx` embeds [Config](#config) and provides the same four methods.
`RegisterFlags` adds the [extended launcher options](../../guides/launcher-options.md).
`Validate`, `Run` and `RunWith` check the extended settings too. The embedded
`Config` holds defaults. Parsed flags are kept separately. `Overrides` takes
priority even if set before parsing.

```go
cfg := od.ConfigEx{Config: od.Config{Program: "Quiz", Silent: true}}
cfg.RegisterFlags(flag.CommandLine)
flag.Parse()
cfg.Overrides.Node = new(uint16(3))
return cfg.Run(play)
```

`LaunchOverrides` accepts the following fields. Nil pointers, empty strings,
zero identifiers and unspecified modes inherit the lower-priority choice.

| Field | Type | Meaning |
| --- | --- | --- |
| `Username`, `Location`, `BBSName` | `string` | Caller and system text. |
| `Security` | `*uint16` | Caller access level, including zero. |
| `TimeLeft`, `MaxTime` | `*time.Duration` | Remaining time limit and door cap in whole minutes. |
| `Columns`, `Rows` | `*uint16` | Terminal width and height, each 1 through 65535. A nil pointer inherits that dimension. |
| `Graphics` | `GraphicsMode` | Select [`GraphicsOff`, `GraphicsANSI`, `GraphicsAvatar` or `GraphicsRIP`](../../guides/launcher-options.md#graphics-modes). The zero value `GraphicsDefault` inherits the mode. |
| `Silent` | `*bool` | Select silent presentation. |
| `Handle`, `Socket` | `uintptr` | One borrowed device handle or one dedicated raw socket. |
| `Mode` | `LaunchMode` | `LaunchInherit` keeps the previous choice. `LaunchDiscover` clears a standalone default. `LaunchStandalone` clears lower-priority files and endpoints. |
| `DropFile` | `string` | Select a file or directory. This conflicts with `LaunchStandalone` at the same priority. |
| `LocalStdio` | `bool` | Keep the caller and classify Unix stdio as local. Explicit Telnet and socket transports conflict with this choice. |
| `Node` | `*uint16` | Node for discovery and play. `nil` inherits the setting. `new(uint16)` requests local node 0. Remote connections use 1 in its place. |
| `Encoding`, `TelnetBinary` | `Encoding`, `TelnetBinary` | Terminal encoding and Telnet fallback. |

Use keyed literals. Embedded fields can be assigned directly after construction,
such as `cfg.Local = true`. For a helper that accepts either configuration,
declare the methods it needs, such as `interface{ Run(func(*od.Door) error) error }`.
Pass a pointer if the helper also registers flags.

## Session ownership

| Call | Contract |
| --- | --- |
| [`cfg.RegisterFlags(fs *flag.FlagSet)`](Config-RegisterFlags.md) | Register [launcher options](../../guides/go.md#session-and-configuration) on `fs`. Parse them before `Run`. |
| [`cfg.Validate() error`](Config-Validate.md) | Neither configuration claims the process. `Config.Validate` checks settings without opening a file. `ConfigEx.Validate` can read the selected primary and companions. |
| [`cfg.Run(fn func(*Door) error) error`](Config-Run.md) | Start one session, run `fn` and clean up on return or panic. |
| [`cfg.RunWith(options Setup, fn func(*Door) error) error`](Config-RunWith.md) | Start a session with native launcher settings and callbacks. |
| [`d.Hangup() error`](Door-Hangup.md) | Disconnect early. Return from the callback for normal shutdown. |
| [`d.ExitInfo()`](Door-ExitInfo.md), [`LastExitInfo()`](Door-ExitInfo.md) | Read the saved `(ExitInfo, bool)` even after shutdown. |
| [`Door.WritebackInfo`](Door-WritebackInfo.md) | Read the accounting result with file and error details. |
| [`d.SetSilent(silent bool) error`](Door-SetSilent.md) | Change silent mode during the session. |
| [`d.Poll() error`](Door-Poll.md), [`d.Sleep(duration time.Duration) error`](Door-Sleep.md) | Service the kernel during computation or a delay. |
| [`d.ResetInactivity() error`](Door-ResetInactivity.md) | Restart the idle timer after meaningful activity. |

`Config.Run` validates before claiming the process. You can correct a
validation error and try again. Once `Run` claims the process, even a
failed setup consumes the only attempt. Setup errors before the callback
starts match `ErrInitialization`.

During `Run` or `RunWith`, goroutines can share the door and its copies.
A session mutex serializes calls, including [command-line splitting](SplitCommandLine.md)
and [notification drains](Door-DrainNotifications.md). The binding does
not pin the application to an OS thread. A blocking call holds the lock
throughout the wait. Another door call cannot interrupt it. Use bounded
waits when other goroutines also need the door.

Join workers before returning from the callback. Cleanup waits for the
active operation. Queued door calls check for shutdown after acquiring
the lock and return `ErrSessionEnded` if the session has ended. A sequence
of calls, such as moving the cursor and printing, can interleave with other
goroutines. Coordinate those sequences in the application.

[Native callbacks](callbacks.md) run inside the operation that triggered
them. Calling the door from one returns `ErrBusy`. The binding also returns
`ErrBusy` for calls made while an application [settings edit](Door-UpdateSettings.md)
is in progress. Never wait inside a callback for another goroutine that
needs the session lock.

On Unix the binding forwards `SIGHUP` automatically. Set
[`DisableSIGHUP`](settings.md#disableflags) in `Setup.BeforeInit` to take
over signal delivery. [`NotifyHangup`](NotifyHangup.md) can run from any
goroutine without waiting for the session lock.

Native shutdown ends all door copies. A fatal V6 startup path can
terminate the process. Return errors to `Run` instead of calling `os.Exit`
or `log.Fatal` inside the callback.

## Errors

Application and cleanup errors can be joined. Caller loss may surface
as `ErrDisconnected` or as `ErrSessionEnded` if V6 exits.

Use `errors.Is` for categories, including those inside joined errors.
Use `errors.As` to obtain a `*OpError` with `Op`, `NativeCode` and `Err`.
[`Error()`](OpError-Error.md) formats the diagnostic and [`Unwrap()`](OpError-Unwrap.md) returns `Err`.

| Condition | Sentinel |
| --- | --- |
| Invalid configuration or arguments | `ErrInvalidParameter`, `ErrEncoding` |
| Ownership or setup | `ErrAlreadyInitialized`, `ErrInitialization`, `ErrBusy` |
| Missing capability | `ErrNoANSI`, `ErrNoRemote`, `ErrUnsupported` |
| Raw I/O or `WithReservation` timeout | `ErrTimeout` (also `os.ErrDeadlineExceeded`) |
| Caller loss or shutdown | `ErrDisconnected`, `ErrSessionEnded` |
| Other native failure | `ErrNative` |

[Reservation.Wait](Reservation-Wait.md) and [Reservation.WaitUntil](Reservation-WaitUntil.md)
report expiry as `false, nil` and leave the request queued. For input methods
that return a boolean, check the error before using that boolean.

## Caller and clock

| `*Door` method | Result |
| --- | --- |
| [`User() (User, error)`](Door-User.md) | `Name`, `Alias`, `Location`, `Security` and comparable `ID` of type `UserID`. |
| [`System() (System, error)`](Door-System.md) | `Name`, `Sysop` and `Node`. |
| [`Terminal() (Terminal, error)`](Door-Terminal.md) | `Columns`, `Rows`, `ANSI`, `RIP` and `Encoding`. |
| [`Connection() (Connection, error)`](Door-Connection.md) | Carrier check returning `Local`, `Connected` or `Disconnected`. |
| [`TimeBudget()`](Door-TimeBudget.md) | Read the effective remaining time, limiting source and sample timestamp together. |
| [`TimeRemaining() (TimeRemaining, error)`](Door-TimeRemaining.md) | Check `AtMaximum` before interpreting `Duration`. |
| [`SetTimeRemaining(t time.Duration) error`](Door-SetTimeRemaining.md) | Set the live balance in whole minutes below 32767. |
| [`Inactivity() (Inactivity, error)`](Door-Inactivity.md), [`SetInactivity(i Inactivity) error`](Door-SetInactivity.md) | Read or set `Warning` and `Timeout` durations. |

[`UserID.Bytes()`](UserID-Bytes.md) and [`User.NameBytes()`](User-NameBytes.md) return copies as `[]byte`.
`User`, `System` and `Terminal` are owned snapshots. Check [`user.ID.Valid()`](UserID-Valid.md)
before comparing opaque IDs. `NameBytes` preserves the original field
for legacy lookups. BBSDEV names use UTF-8 independently of the terminal.
Query `TimeRemaining` for the live balance. `AtMaximum` can mean unlimited
time or a saturated counter. Changes use whole minutes and must leave
space for the initial deduction. V6 can add that deduction back when
rewriting [legacy files](../../guides/door-information-formats.md) such as DOOR.SYS.
BBSDEV.DRP and DOOR32.SYS stay unchanged. A nil inactivity policy keeps
the default. An empty `&opendoors.Inactivity{}` disables idle checks.
Use whole seconds through 32767 and keep the warning within the timeout.
