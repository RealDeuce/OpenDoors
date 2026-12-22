# Writing a Go door

The unpublished Go package runs one synchronous door session in a dedicated
process. It uses cgo and the console sources from the same checkout. Go
1.26.12 and a C compiler are the minimum tested combination on FreeBSD.
The [implementation plan](../development/go-implementation-plan.md)
records the scope and the contract for a future V7 backend.

For method signatures and return values, see the [Go API reference](../reference/go/index.md).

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

The callback owns all door calls and runs on a pinned OS thread. Return
errors to `Run` so cleanup can finish before `log.Fatal` exits the process.
A fatal native startup error can still terminate the process. See
[session ownership](../reference/go/index.md#session-ownership) and
[errors](../reference/go/index.md#errors) for details.

Register flags on your own `flag.FlagSet` or set the fields directly.

| Flag | Effect |
| --- | --- |
| `--local`, `-l` | Ignore caller records. The last local or drop option wins. |
| `--drop`, `-d` | Select a file or directory. The BBSDEV_DRP environment setting has priority outside local mode. |
| `--node`, `-n` | Set a default node from 1 to 65535. Launcher data can override it. |
| `--time`, `-t` | Set a maximum in minutes through 1440. Zero removes the cap. |
| `--silent` | Suppress the name prompt and request silent local presentation. |
| `--telnet-binary` | Supply an inherited fallback of `none`, `rx`, `tx` or `both`. |

On Unix, `--local` and `Config.Local` automatically select UTF-8 for a
[UTF-8 locale](../reference/go/Config-Run.md#local-encoding). To run a local
door in a CP437 terminal regardless of the locale, set
`cfg.Encoding = opendoors.CP437` before calling `Run`.

Program and version fields each fit 39 CP437 bytes. Drop and log paths
fit 59 and 79 bytes. Windows paths must be ASCII. Use `Validate` before
starting if you want to report configuration problems separately.

## Display and events

The [Go examples](https://github.com/RealDeuce/OpenDoors/tree/master/go/examples)
build with the same options as Hello. Run `go run ./go/examples/ski --local --silent`
from the repository root to try [timed keyboard events](../reference/go/terminal.md#keyboard).
Ski writes scores in the working directory.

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
