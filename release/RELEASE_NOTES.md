# OpenDoors 6.5.0

OpenDoors 6.50 adds caller inspection, session time budgets, configurable
prompts, independent file locks and retained terminal rendering to C,
C++20, Go, Python and Rust. The development interface level is SDK revision 9.

## Upgrading from 6.4

- Rebuild with matching headers, bindings and libraries. Install the
  entire include tree in a fresh prefix and reconfigure CMake consumers.
  Use `ODoors65.dll` on Windows and the 6.5 shared library on Unix and
  macOS. Keep the previous runtime for existing binaries.
- Check existing save keys. Legacy decimal accounts retain the original
  spelling in launch information and project to the low 16 bits in the
  control record. Previously overflowing numbers can select a different
  legacy ID. Compare the source account with saved records before migration.
- Full Wildcat DOOR.SYS layouts check SYSINFO.DAT and USERINFO.DAT.
  Companion values can change a name, alias or graphics setting. Disable
  companion lookup if your door depends on primary-only values.
- When using automatic carrier detection, poll until the session ends so
  queued input survives a socket half-close. Check the independent writeback
  diagnostic for accounting failures, including after carrier loss.
- Inherited raw and Telnet sockets remain nonblocking at handoff. If
  the BBS needs blocking I/O, it must restore it before resuming.

## Highlights

- Inspect a drop file, validate the original identity and connection, then
  start from the saved record. Use ordered discovery or specify a format
  for an arbitrary filename. Long paths and explicit overrides work across
  the five languages.
- Preserve untouched legacy fields and sub-minute balances when returning
  caller data. Refuse stale host files and report the affected path.
- Set a deadline after login without charging unused BBS time. Configure
  warnings, edit prompts and page text during the session.
- Draw changed cells with Unicode and indexed colors, query terminal size
  and poll timestamped input. Run a local editor before starting a door.
- Coordinate gameplay and maintenance with shared and exclusive file locks.
  Test executables using scripted loopback callers and synchronized nodes.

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
