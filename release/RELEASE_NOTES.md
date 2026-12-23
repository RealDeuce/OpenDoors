# OpenDoors 6.4.0

OpenDoors 6.40 introduces bindings for C++20, Go, Python and Rust, a
DOS32 SDK and support for `DOORDROP.INI` 1.0. The SDK and bindings use
the package version `6.4.0`.

## Upgrading from 6.3

**Rebuild doors and plugins with the 6.4 headers and libraries.** MinGW
now uses the same byte packing as MSVC for `tODControl`. Mixing a 6.3
MinGW application with the new layout can read or write the wrong fields.
Use `ODoors64.dll` for both x86 and x64, selecting the build that matches
the application's architecture and runtime. The digits identify the ABI.
Keep the 6.3 runtime for existing doors.

The input event structure has grown on every platform. Rebuild static
consumers too. A 6.3 `tODInputEvent` buffer is too small for the new
input functions. For Unicode code points, use `GETIN_UNICODE`. UTF-8
sessions using `BBSDEV.DRP` now return CP437 for ordinary reads.

On Unix and Windows, inherited raw and Telnet sockets remain nonblocking
when the door exits. A BBS that needs blocking I/O must restore it before
resuming normal operation.

Unix and macOS shared libraries now use ABI 6.4. Select the new SDK with
`find_package(OpenDoors 6.4 CONFIG REQUIRED COMPONENTS Shared)` or the
corresponding static component. Clear old SDK paths before rebuilding.
The public C version macro is `OD_VERSION 0x640`.

## Highlights

- Use the Windows console frontend or build the optional graphical local
  display from source. The display supports indexed bitmap output and
  pointer events. Enable it with `-DOPENDOORS_BUILD_LOCAL_DISPLAY=ON`.
- Launch doors with `BBSDEV.DRP` or a read-only `DOORDROP.INI` file.
  For the latter, pass the absolute filename with `-D` or set `DOORDROP_INI`.
  Use `od_get_user_id()` to retrieve the exact `USER_KEY`.
- Coordinate nodes using filesystem reservations and try the portable
  Vote and Ski examples.
- OpenDoors batches socket display output and flushes it before returning
  to the door, calling application code or waiting for input. Display
  writes time out after one second without progress. OpenDoors enables
  `TCP_NODELAY` and restores the inherited value on normal close.
- Use deadline-based input and resumable sends. Doors can inspect Telnet
  BINARY state and pause unsolicited output while transferring data.
- Fixed a Windows shutdown race that could crash a door on closing the
  operator window during chat.

## Language bindings

- **C++20** — Use `opendoors.hpp` from the desktop SDK.
- **Go** — Import `github.com/RealDeuce/OpenDoors/v6/go/opendoors`.
  The module shares the native Git tag. Request the exact tag when
  testing a release candidate.
- **Python** — The `opendoors` extension bundles the native console code.
  It requires GIL-enabled CPython 3.11 or later.
- **Rust** — `opendoors` provides the safe API and `opendoors-sys` provides
  the raw C bindings. Both support bundled builds and installed SDKs.

The full repository contains the binding sources and build guides.
The native release workflow does not upload to PyPI or crates.io.
The C and DOS builds do not require the binding toolchains.

## Native source

Use `OpenDoors-<version>-src.tar.gz` for C and C++ packaging. It includes
the native build files, DOS support, C++20 headers, examples, tests and
third-party sources. The archive extracts into `OpenDoors-<version>/`.
The release includes an attested `SHA256SUMS` file for all 13 archives.
GitHub's automatic source downloads contain the full repository.

## SDKs

- MSVC x86 and x64 SDKs contain the shared DLL, import library, `/MD` static
  library, and `/MT` static library.
- MinGW SDKs are supplied for MINGW32/i686, MINGW64/x86_64, and
  UCRT64/x86_64. They are separate from and not link-compatible with MSVC
  libraries.
- One Open Watcom x86 SDK covers Windows 95 and NT 4.0. It includes the
  static C library, compiled Windows resources, a linker response file and
  a GUI example. Console and lifecycle tests run under both Wine profiles.
- macOS SDKs are supplied separately for x86_64 targeting macOS 10.13 and
  arm64 targeting macOS 11.0.
- DOS large-model SDKs are supplied for Open Watcom and Turbo C 2.01. The
  Turbo C compiler is not redistributed.
- The Open Watcom 32-bit DOS SDK contains `-3r` and `-3s` flat-model libraries
  plus native DOS/32A LX `-3r` examples with the extender embedded. The
  libraries are tested with both the DOS/4GW and DOS/32A linker systems. This
  product uses DOS/32 Advanced DOS Extender technology.
- Reference documentation and example/personality source are supplied in one
  platform-neutral offline bundle.

The public C headers are `OpenDoor.h` and the DOS personality header `ODStat.h`.
Installed CMake consumers may request `OpenDoors::Shared`,
`OpenDoors::Static`, or the MSVC-only `OpenDoors::StaticMT` target.
