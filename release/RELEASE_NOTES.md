# OpenDoors 6.6.0

**Unreleased** — Development continues against the 6.5.0 baseline.
Further features and fixes will be included in 6.6.0.

## Operator display

Rust, Go and Python can build the optional operator window directly from
the bundled sources. Select `local-display` for Cargo or maturin and
`opendoors_local_display` for Go. The candidate wheels include this feature.
Set `OPENDOORS_LOCAL_DISPLAY=window` at runtime. X11 and Windows GDI
support bitmaps. macOS text windows require the Quartz helper.

C and C++ use `OPENDOORS_BUILD_LOCAL_DISPLAY=ON`. The desktop SDK
workflow enables this option for MSVC, MinGW and macOS. The extra MSVC
static-CRT library and legacy toolchains keep their original displays.

Cursor positioning now respects the graphical window's original text
grid even when the launching terminal is larger or smaller. Local text
terminals still follow console resizes.

Build all components from the same revision. The new ABI line uses
`ODoors66.dll` on Windows and 6.6 on Unix and macOS. Keep the 6.5
runtime for existing applications.

## Language bindings

- **C++20** — Use `opendoors.hpp` from the desktop SDK.
- **Go** — Import `github.com/RealDeuce/OpenDoors/v6/go/opendoors`.
  The module shares the native Git tag. Request the exact tag when
  testing a release candidate.
- **Python** — Candidate `opendoors` wheels bundle the operator display.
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
The release workflow generates an attested `SHA256SUMS` file for all 13 archives.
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
