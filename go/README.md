# OpenDoors for Go

This unpublished module is under development. See the
[implementation plan](../docs/development/go-implementation-plan.md) and
[verification record](VERIFICATION.md) for scope and platform evidence.
The Go toolchain, cgo and a native C compiler are required. Start with Go
1.26 on FreeBSD. The module has no external Go dependencies.

The [Go API reference](../docs/reference/go/index.md) covers session ownership,
display, input, binary transfers and shared files. The
[extended API](../docs/reference/go/capabilities.md) covers live settings,
operator hooks, cell rectangles, windows, menus, editors, bitmap display,
native launcher options and child programs. See the
[multiline editor example](../docs/reference/go/Door-EditText.md#example),
[settings fields](../docs/reference/go/settings.md) and
[callback guide](../docs/reference/go/callbacks.md) for details.

## Try a local door

In a new application directory, create a file named `main.go`.

```go
package main

import (
    "log"

    "github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

func main() {
    cfg := opendoors.Config{Program: "Greeting", Version: "1", Local: true, Silent: true}
    err := cfg.Run(func(d *opendoors.Door) error {
        caller, err := d.User()
        if err != nil {
            return err
        }
        return d.Printf("Hello, %s!\n", caller.Name)
    })
    if err != nil {
        log.Fatal(err)
    }
}
```

For a local build of the 6.4.0 candidate, point the replacement at the
repository root. The `/v6` suffix belongs to the module path.

```sh
go mod init example.org/greeting
go mod edit -require github.com/RealDeuce/OpenDoors/v6@v6.4.0
go mod edit -replace github.com/RealDeuce/OpenDoors/v6=/path/to/OpenDoors
go run .
```

After publication, a fresh application can use
`go get github.com/RealDeuce/OpenDoors/v6/go/opendoors@v6.4.0`
in place of both `go mod edit` commands.

Use a disposable working directory and trusted launcher records. Run a
single session in a dedicated process. Goroutines can share the door.
Operations run one at a time, so a blocking read delays other door calls.
Join workers before the callback returns and all door copies expire. Use
`errors.Is` to recognize `ErrSessionEnded` after native shutdown. Cleanup
runs on return, error and panic. Some fatal V6 startup failures terminate
the process, so call `log.Fatal` only after `Run` returns.

## Selecting the native library

By default cgo compiles the console sources in `src/` directly. An
installed SDK has no effect on this choice. Each small C file in
`opendoors/internal/native/` includes one translation unit. Keep these
in sync with the console source list from `src/CMakeLists.txt`. Windows
resource objects are produced from the original resource script, icons
and bitmap by the maintainer with `python3 go/tools/resources.py`. It
requires both MinGW windres tools. Use `--check` to check for drift.

For shared linkage, install the CMake SDK from this revision. On FreeBSD
or Linux, with the matching SDK in `/opt/opendoors`, run

```sh
export PKG_CONFIG_PATH=/opt/opendoors/lib/pkgconfig
export LD_LIBRARY_PATH=/opt/opendoors/lib
go run -tags opendoors_system .
```

Use `DYLD_LIBRARY_PATH` for macOS or place the Windows SDK's `bin`
directory on `PATH`. Use the target's `opendoors-shared.pc` and matching
headers and libraries. Use a 6.4.x SDK and rebuild for the
[6.4 ABI](../docs/guides/versioning.md#upgrading-from-63-to-64).
After replacing an installed SDK, force a fresh build with
`go build -a -tags opendoors_system .` and verify the loader path.

## Use the examples

The [Go guide](../docs/guides/go.md) covers flag precedence and session
ownership. See [Example doors](../docs/guides/examples.md) for file formats.
From the root try `go run ./go/examples/hello --local --silent`. Run
[Vote](examples/vote/) and [Ski](examples/ski/) from disposable working
directories. [Vote](../docs/guides/go.md#vote) demonstrates a custom
configuration keyword, paged menus and multi-node updates.
[Grand Slalom](../docs/guides/go.md#grand-slalom) demonstrates timed
steering, terminal graphics and dated high scores. [Binary](examples/binary/)
expects a remote protocol client and a length-prefixed frame.

For a bundled Windows cross-build with an installed MinGW toolchain, use

```sh
CGO_ENABLED=1 GOOS=windows GOARCH=amd64 CC=x86_64-w64-mingw32-gcc \
  go build -o hello.exe ./go/examples/hello
```

Use `GOARCH=386` with `i686-w64-mingw32-gcc` for x86. For shared
cross-builds clear host `PKG_CONFIG_PATH` and set `PKG_CONFIG_LIBDIR`
to the target SDK's pkg-config directory. Link against the matching
`libODoorW.dll.a` and ship or locate `ODoors64.dll` at runtime.
Check `go env GOOS GOARCH CC CGO_ENABLED` if the private native package
has no buildable files. A DLL import failure can mean a stale SDK or the
wrong architecture. Check imports with the target's `objdump -p`.

## Maintainers

Run `python3 go/tools/verify.py` from the repository root. The
[verification record](VERIFICATION.md) lists the installed prerequisites
for the full rehearsal. [contract.tsv](contract.tsv) groups C names by
kind, Rust layer, Go treatment and test owner. A native owner delegates
to the named evidence in the public acceptance contract. The bridge
checker compares native function calls and control fields with this map.
See [release and relinking notes](RELEASING.md) before distribution.
