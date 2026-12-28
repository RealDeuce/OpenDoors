# opendoors-sys

The `local-display` feature enables bundled operator windows in the
6.6.0 development tree. Use C17 with atomics, X11 headers on Linux or
FreeBSD, or GDI on Windows. Set `OPENDOORS_LOCAL_DISPLAY=window` at
runtime. macOS text windows require the separate Quartz helper.

Raw Rust 2021 declarations for the OpenDoors 6.6 C API. Use Rust 1.88
or later. Prefer the
`opendoors` crate for writing a door. The default `bundled` feature builds
the static console library using a C compiler and, on Windows, resource
tools. Use `cargo add opendoors-sys --no-default-features` for system
integration. Either `OPENDOORS_PREFIX` or `OPENDOORS_LINK` explicitly
selects an installed SDK. Its link mode is `shared` by default or `static`
on request. Installed SDKs must include the current 6.6 transport functions,
including both Telnet BINARY accessors. Cargo checks declarations and link
availability in installed mode. No build-time binding generator is required.
See the [workspace guide](https://github.com/RealDeuce/OpenDoors/tree/master/rust)
for loading, testing and regeneration instructions.

The caller is responsible for the process-global lifecycle, thread
serialization, callback ABI, bounds, pointer lifetimes and unaligned access
to packed Windows fields. A callback must never unwind through C. Native
calls can initialize or shut down the toolkit and can exit the process.

Windows bundled and installed static builds include the console personality
helpers and `szStatusText` from `ODStat.h`. Use the same static library for
every consumer of these symbols. The DLL does not export them.

Declarations generated from OpenDoor.h and ODStat.h in Brian Pirie's OpenDoors toolkit.
Licensed under LGPL-2.0-or-later. The distributed LICENSE contains the
repository's LGPL 2.1 text.
