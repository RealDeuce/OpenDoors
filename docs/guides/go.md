# Writing a Go door

The unpublished Go package runs one synchronous door session in a dedicated
process. It uses cgo and the console sources from the same checkout. Go
1.26.12 and a C compiler are the minimum tested combination on FreeBSD.
The [implementation plan](../development/go-implementation-plan.md)
records the scope and the contract for a future V7 backend.

## Greet a caller

From the OpenDoors root, run the example with an attached keyboard.

```sh
go run ./go/examples/hello --local --silent
```

For your own module, start in a new directory and point Go at your checkout.
The local replacement makes the whole source tree available to cgo.

```sh
go mod init example.org/greeting
go mod edit -require github.com/RealDeuce/OpenDoors@v0.0.0
go mod edit -replace github.com/RealDeuce/OpenDoors=/absolute/path/to/OpenDoors
```

Create `main.go` with this code.

```go
package main

import (
    "flag"
    "log"

    "github.com/RealDeuce/OpenDoors/go/opendoors"
)

func main() {
    cfg := opendoors.Config{Program: "Hello", Version: "1.0"}
    cfg.RegisterFlags(flag.CommandLine)
    flag.Parse()
    if err := cfg.Run(hello); err != nil {
        log.Fatal(err)
    }
}

func hello(d *opendoors.Door) error {
    user, err := d.User()
    if err != nil {
        return err
    }
    if err := d.Printf("Hello, %s!\n", user.Name); err != nil {
        return err
    }
    if err := d.Println("Press any key to return to the BBS."); err != nil {
        return err
    }
    _, err = d.ReadKey()
    return err
}
```

Try `go run . --local --silent` or build with `go build .` and let a BBS
launch the executable. A remote caller named Ada sees

```text
Hello, Ada!
Press any key to return to the BBS.
```

Use disposable caller files when testing. Only accept trusted launcher
paths and inherited handles. Run `go doc github.com/RealDeuce/OpenDoors/go/opendoors.Door`
inside the application module for the method list.

## Choose a shared library

Use `go build -tags opendoors_system .` with a matching CMake SDK from
this revision. Check `pkg-config --cflags --libs opendoors-shared` first.
Point `PKG_CONFIG_PATH` at the SDK's `lib/pkgconfig` directory. Keep
`lib` on the loader path with `LD_LIBRARY_PATH` on FreeBSD and Linux
or `DYLD_LIBRARY_PATH` on macOS. Put the matching Windows `bin` on
`PATH`. Use the target's MinGW compiler and import library for the DLL.

Use the [6.4 ABI](versioning.md#upgrading-from-63-to-64). The MinGW control
block layout changed after 6.3.0. Rebuild with matching headers and
libraries and keep the 6.3 runtime for older applications.
Check the **loaded** library as well as the headers. Force
`go build -a -tags opendoors_system .` after replacing an SDK.
A default build ignores the SDK and needs no source download, CMake
step or resource generator in the consuming project.

## Session and configuration

`Config.Run` validates before claiming the process. You can correct a
validation error and try again. Once `Run` claims the process, even a
failed setup consumes the only attempt. Setup errors before the callback
starts match `ErrInitialization`. Use `errors.Is` to check both the
category and the cause.

The callback owns every door call and runs on a pinned OS thread.
Use other goroutines for ordinary Go work and pass their results to
the owner. Overlapping calls can return `ErrBusy`. The guard cannot
enforce goroutine identity.

Return errors to `Run`. Cleanup runs on return or panic. Use `Hangup`
to disconnect early. Native shutdown ends all door copies. A fatal V6
startup path can terminate the entire process. Avoid calling `os.Exit`
or `log.Fatal` inside the callback. Use `errors.As` with a
`*opendoors.OpError` for the operation and backend-specific diagnostic
code. Application and cleanup errors can be joined. A caller loss
may surface as `ErrDisconnected` or as `ErrSessionEnded` if V6 exits.

Register flags on your own `flag.FlagSet` or set the fields directly.

| Flag | Effect |
| --- | --- |
| `--local`, `-l` | Ignore caller records. The last local or drop option wins. |
| `--drop`, `-d` | Select a file or directory. The BBSDEV_DRP environment setting has priority outside local mode. |
| `--node`, `-n` | Set a default node from 1 to 65535. Launcher data can override it. |
| `--time`, `-t` | Set a maximum in minutes through 1440. Zero removes the cap. |
| `--silent` | Suppress the name prompt and request silent local presentation. |
| `--telnet-binary` | Supply an inherited fallback of `none`, `rx`, `tx` or `both`. |

Program and version fields each fit 39 CP437 bytes. Drop and log paths
fit 59 and 79 bytes. Windows paths must be ASCII. Use `Validate` before
starting if you want to report configuration problems separately.

`User`, `System` and `Terminal` are owned snapshots. Check `user.ID.Valid()`
before comparing opaque IDs. `NameBytes` preserves the original field
for legacy lookups. BBSDEV names use UTF-8 independently of the terminal.
Query `TimeRemaining` for the live balance. `AtMaximum` can mean unlimited
time or a saturated counter. Changes use whole minutes and must leave
space for the initial deduction. V6 can add that deduction back when
rewriting [legacy files](door-information-formats.md) such as DOOR.SYS.
BBSDEV.DRP and DOOR32.SYS stay unchanged. A nil inactivity policy keeps
the default. An empty `&opendoors.Inactivity{}` disables idle checks.
Use whole seconds through 32767 and keep the warning within the timeout.

## Display and events

Use `Print`, `Println` and `Printf` like the corresponding fmt functions.
Backticks and percent signs in the result are literal. A bare LF becomes
CR LF. CR LF and standalone CR retain their meaning. Use one `TextWriter`
for a stream split across writes. It counts accepted UTF-8 bytes, keeps
incomplete sequences and remembers a trailing CR. Call `Flush` before
changing streams. It also flushes native standard output on the Unix
stdio transport. In strict mode a partial final character returns
`ErrEncoding`. A rejected write accepts zero new bytes.

The display model has CP437 cells. Strict conversion rejects text outside
that repertoire before output. `EncodingErrors: opendoors.Replace` uses
`?` for unavailable glyphs and U+FFFD for malformed UTF-8 input. V6 can
convert display bytes to UTF-8 for the connection. Control characters
still affect the terminal. Successful display calls indicate acceptance
without confirming delivery.

| Method | Use |
| --- | --- |
| `WriteEncoded` | Counted CP437 including NUL, both destinations or remote only. |
| `WriteEmulated` | Trusted native codes without NUL, both destinations or local only. |
| `SendFile` | Trusted display file. Omit the extension for native format selection. |
| `SetCursor`, `Cell`, `DrawBox`, `Scroll` | Zero-based row and column, inclusive rectangle edges. V6 boxes fit 80 by 25. |
| `SaveScreen`, `RestoreScreen` | Opaque snapshots valid for one session and matching dimensions. |

Check `Terminal.ANSI` before drawing. Offer plain output when unavailable.
Use `ReadKey` for one key or `ReadEvent` to keep the source. `KeyRune`
includes control characters. `Answer` accepts printable ASCII choices
without echo.

`ReadLine` limits input to the requested number of bytes in the connection
encoding. CR, LF and CRLF each end one line. CR returns immediately, and
the next decoded read skips a paired LF from the same source. A raw read
receives that LF unchanged. Echo uses CP437 even on UTF-8 connections.
In strict mode an unrepresentable character ends the read with
`ErrEncoding`. Replacement mode echoes `?` and keeps the original character
in the returned string.

Finite waits for input, sleep, raw I/O and reservations round up to whole
milliseconds and accept up to 4,294,967,294 milliseconds (about 49.7 days).
`ReadEventTimeout` returns false and a nil error on expiry. Partial UTF-8
survives a timeout. Zero polls, although V6 escape translation can wait
up to 250 ms between bytes. `ClearInput` discards partial text as well
as type-ahead. Use `Poll` during computation or `Sleep` to wait while
servicing the kernel. Ski recalculates the time left before each input
wait so steering cannot postpone a frame indefinitely.

## Binary exchange

`ReadRaw` and `WriteRaw` operate on remote bytes. Finish or discard
partially decoded text before switching to raw input. Zero makes a single
attempt, a positive duration bounds the wait, and `WaitForever` removes
the deadline. Reads wait for the first byte then drain available input.
Check the count even on `ErrTimeout`. Resume a write with exactly
`p[n:]` because the count refers to original bytes before framing.
Use `RawStream` with absolute deadlines and `io.ReadFull` for fixed records.
Deadlines beyond the finite wait limit return `ErrInvalidParameter` and
leave the previous deadlines in effect. A zero `time.Time` clears a deadline.

Wrap the whole exchange including retries in
`WithUnsolicitedOutputDisabled`. Restoration may deliver deferred
warnings or end the session. If the exchange already ended the session,
for example with `Hangup`, restoration is skipped. Telnet still escapes
IAC and NVT can translate CR. Keep CR LF together. The fallback does
no negotiation.
Check `TelnetBinary` after reads for a STATUS report changing either
direction. Windows can return the inherited socket in nonblocking mode.

The Binary example expects a dedicated client on a plain socket or a
bidirectional BINARY connection. After `ODBIN1`, send a two-byte
big-endian length and up to 4096 bytes. It echoes one frame within a
ten-second budget.

## Notifications and shared records

With `Config.Notifications` enabled, drain events after calls and before
returning from the callback. The oldest 32 are retained in order with
an overflow count for later events. The door assumes responsibility for
displaying intercepted time and idle warnings. Messages fit 160 CP437
bytes. Chat transitions, observed loss of carrier and exit are events.
An exit event does not identify every shutdown cause.

Use a common `Config.Registry` on every node. Keep `WithReservation`
callbacks short. Prompt outside the callback and finish writing, flushing
and closing files before release. Door calls during the reservation
return `ErrBusy`. The timeout covers ticket waiting. Filesystem operations
may take longer. Local sessions share a single identity.

- Vote uses `VOTE.SYN`, `VoteUsers`, `VoteQuestions` and `vote.log`.
  It shares C and Rust's 236-byte `vote.usr` and 664-byte `vote.qst`
  records. Use the same encoding on all nodes. A failed question write
  triggers an attempt to clear the vote flag. A crash can split the two
  updates because V6 holds only one ticket. Inspect any leftover `.new`
  file and reconcile both records before resuming.
- Ski shares the [Rust score format](rust.md#example-data),
  `ski-rust.tsv`, `ski-rust.syn` and the `SkiScores` reservation.
  The C game's `skigame.dat` remains separate.
