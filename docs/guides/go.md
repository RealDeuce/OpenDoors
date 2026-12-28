# Writing a Go door

The [Go package](https://pkg.go.dev/github.com/RealDeuce/OpenDoors/v6/go/opendoors)
runs one synchronous door session in a dedicated process. It uses cgo and the console sources from the same module. Go
1.26.12 and a C compiler are the minimum tested combination on FreeBSD.

For method signatures and return values, see the [Go API reference](../reference/go/index.md).

## Greet a caller

From the OpenDoors root, run Hello with an attached keyboard. Like the C
example, it prints two lines and waits for one key before returning to the BBS.

```sh
go run ./go/examples/hello --local --silent
```

For the 6.5.0 release, start in a new directory. The `/v6` suffix identifies
the major version.

```sh
go mod init example.org/greeting
go get github.com/RealDeuce/OpenDoors/v6/go/opendoors@v6.5.0
```

To test a local checkout, run
`go mod edit -replace github.com/RealDeuce/OpenDoors/v6=/absolute/path/to/OpenDoors`.
The module lives at the repository root.

To personalize the greeting, create `main.go` with this code.

```go
package main

import (
    "flag"
    "log"

    "github.com/RealDeuce/OpenDoors/v6/go/opendoors"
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
paths and inherited handles. Run `go doc github.com/RealDeuce/OpenDoors/v6/go/opendoors.Door`
inside the application module for the method list.

## Bundled operator window

For the 6.6.0 development tree, use `go build -tags opendoors_local_display .`
and set `OPENDOORS_LOCAL_DISPLAY=window` at runtime. See the
[display prerequisites](building.md#bundled-operator-windows).

## Choose a shared library

Use `go build -tags opendoors_system .` with a matching CMake SDK from
this revision. Check `pkg-config --cflags --libs opendoors-shared` first.
Point `PKG_CONFIG_PATH` at the SDK's `lib/pkgconfig` directory. Keep
`lib` on the loader path with `LD_LIBRARY_PATH` on FreeBSD and Linux
or `DYLD_LIBRARY_PATH` on macOS. Put the matching Windows `bin` on
`PATH`. Use the target's MinGW compiler and import library for the DLL.

Use the [6.6 ABI](versioning.md#upgrading-to-66). Rebuild with matching headers
and libraries and retain the previous runtime for older applications.
Check the **loaded** library as well as the headers. Force
`go build -a -tags opendoors_system .` after replacing an SDK.
A default build ignores the SDK and needs no source download, CMake
step or resource generator in the consuming project.

## Session and configuration

Goroutines can share the `*Door` during `Run`. Calls run one at a time.
A blocking read continues servicing native timers but holds up other door
calls, including `Hangup`. Use a bounded read if another goroutine needs
to update the screen or stop the session. Unrelated Go work can proceed.

For example, run a lookup while waiting for a key. Here `lookup` returns
a string and does its work without calling the door.

```go
result := make(chan string, 1)
go func() { result <- lookup() }()
_, err := d.ReadKey()
text := <-result
if err != nil {
    return err
}
return d.Println(text)
```

Join workers before returning from the callback. Return errors to `Run` so
cleanup can finish before `log.Fatal` exits the process. A fatal native
startup error can still terminate the process. See
[session ownership](../reference/go/index.md#session-ownership) and
[errors](../reference/go/index.md#errors) for details.

On Unix, the binding receives `SIGHUP` through `os/signal` and reports
carrier loss automatically. To handle the signal yourself, set
`od.DisableSIGHUP` in `Setup.BeforeInit` and call
[`od.NotifyHangup()`](../reference/go/NotifyHangup.md) from your listener.

Register flags with `ConfigEx.RegisterFlags` on your own `flag.FlagSet` for
the precedence below. `Config.RegisterFlags` retains the previous behavior,
including `--node` and `--drop` as defaults.

| Flag | Effect |
| --- | --- |
| `--local`, `-l` | Ignore caller records. The last local or drop option wins. |
| `--drop`, `-d` | Select a file or directory ahead of environment discovery. |
| `--node`, `-n` | Use node 0 through 65535 for discovery and play. Zero requests local mode. Remote connections use node 1 in its place. |
| `--time`, `-t` | Set a maximum in minutes through 1440. Zero removes the cap. |
| `--silent` | Suppress the name prompt and request silent local presentation. |
| `--telnet-binary` | Supply an inherited fallback of `none`, `rx`, `tx` or `both`. |

### Which node wins?

`Setup.Arguments` passes [native options](../reference/api/od_parse_cmd_line.md)
to OpenDoors. Native `-N 4` sets a starting node. The environment can
change it during discovery, and the selected caller record can supply
the session node. The portable `--node` flag registered by
`ConfigEx.RegisterFlags` overrides both sources during discovery and play.
An explicit `cfg.Overrides.Node` takes priority over that flag.

For example, suppose DOOR32.SYS names node 3 and the application also
passes `Setup{Arguments: []string{"-N", "4"}}` to `ConfigEx.RunWith`.

| Additional selection | Session node |
| --- | --- |
| None | 3 from DOOR32.SYS |
| Portable `--node 5` | 5 |
| Portable `--node 5` and `cfg.Overrides.Node = new(uint16(7))` | 7 |

The older `Config.RegisterFlags` stores `--node` as a default. Use
`ConfigEx.RegisterFlags` when the command line must win over a file.

### Local and remote launches

As in 6.4.0, `Config{Local: true}` ignores `DropFile` on every node.
Use `ConfigEx` for an explicit `--node 0 --drop file` combination.
Its `Overrides.Mode` defaults to `LaunchInherit`. Set `LaunchStandalone`
to clear lower-priority connections and paths. Set `LaunchDiscover`
to clear a local default, like `--local=false`. Discovery can still select
a local caller. An explicit node zero by itself still starts standalone.
Supply a path to load a caller on node zero. A remote endpoint promotes
node zero to one. To retain the caller and classify a Unix stream
as local, use `Overrides.LocalStdio`. See the [validation rules for Config and ConfigEx](../reference/go/Config-Validate.md).

Use [`ConfigEx`](../reference/go/index.md#configex) to register [additional launcher options](launcher-options.md)
for caller overrides, [terminal dimensions](launcher-options.md#terminal-dimensions),
[graphics modes](launcher-options.md#graphics-modes), UTF-8 and inherited connections.
For example, `--drop door32.sys --socket 7` uses the inherited raw socket
and still loads the caller from the file.

Use `--drop BBSDEV.DRP` or `--drop DOORDROP.INI` to
[select a caller file](launcher-options.md#selecting-a-caller-file) by name.
For other filenames, set `BBSDEV_DRP` or
`DOORDROP_INI` to the absolute path. Identity fields use UTF-8 even on
CP437 connections.

On Unix, `--local` and `Config.Local` automatically select UTF-8 for a
[UTF-8 locale](../reference/go/Config-Run.md#local-encoding). To run a local
door in a CP437 terminal regardless of the locale, set
`cfg.Encoding = opendoors.CP437` before calling `Run`.

Program and version fields each fit 39 CP437 bytes. Log paths
fit 79 bytes. Windows paths must be ASCII. Use `Validate` before
starting if you want to report configuration problems separately.

## Display and events

Build the [Go examples](https://github.com/RealDeuce/OpenDoors/tree/master/go/examples)
from the repository root. Run the executables from a disposable directory
so the examples can create their [shared files](examples.md) there.

```sh
work=$(mktemp -d)
go build -o "$work/" ./go/examples/ski ./go/examples/vote
cd "$work"
```

### Grand Slalom

Run `./ski --local --silent`. Press Enter to start, Q to steer left and W
to steer right. The arrow keys and A/D also work. Each beep marks a
narrower course. After a collision, press Enter to return to the menu.
H shows the top 15 scores and E returns to the BBS with exit status 10,
as in the C example. The `go run` launcher reports this as `exit status 10`.

Follow `race` in `go/examples/ski/main.go` to see how drawing and
[timed keyboard events](../reference/go/terminal.md#keyboard) share one
100 ms deadline. ANSI terminals redraw the skier as a track. AVATAR
terminals use block graphics and plain terminals use an ASCII course.
The score table uses the [SKI2 format](examples.md#ski). Keep older
`SKI1` files separate. Go displays record dates in local time.

### Vote

Run `./vote --local --silent`. Press A to create a question, V to answer
one and R to see the results. Select a question with 1–9 or A–H, use
N and P to change pages and Q to leave the list. Type an answer number
and press Enter. Open questions also accept A for a new response.
On the main menu P pages the operator, E returns to the BBS and H asks
for confirmation before hanging up.

By default the results list contains only questions you have answered.
Put `ViewUnanswered Yes` in `door.cfg` to see all questions. The
`ConfigLine` hook in `go/examples/vote/main.go` handles this option.
The example tries a terminal-specific `VOTE` menu file before drawing
its own menu. See `cast` in `records.go` for the vote flag recheck and
recovery when writing the question fails.

## Edit a multiline message

Inside the session callback, pass a draft to
[Door.EditText](../reference/go/Door-EditText.md). Use an empty string
to start a new message. The editor requires ANSI or AVATAR and uses CP437
even in a UTF-8 session.

```go
func compose(d *opendoors.Door, draft string) (string, error) {
    text, err := d.EditText(draft, opendoors.TextEditor{Capacity: 8192})
    if err != nil {
        return draft, err
    }
    return text, nil
}
```

This limits the message to 8192 encoded bytes. Escape and Ctrl-Z both
finish editing and keep the changes. Save the returned string in your
application. To let the caller discard edits or resume typing, see the
[Save, Continue and Discard menu](../reference/go/Door-EditText.md#example).

## Binary exchange

Use the Binary example with an [ODBIN1 client](examples.md#binary).
See [raw transfers](../reference/go/services.md#raw-transfers) for stream
deadlines and resuming partial writes.

## Notifications and shared records

Use [notifications](../reference/go/services.md#notifications) to collect
warnings after native calls. Vote and Ski demonstrate how to protect
[shared records](examples.md) with a [reservation callback](../reference/go/services.md#shared-files).
