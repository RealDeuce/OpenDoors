# OpenDoors for Rust

This optional workspace has two Rust 2021 crates.
`opendoors-sys` provides unsafe declarations for the OpenDoors 6.4 ABI.
`opendoors` owns a session and isolates the native interface in its private
backend. Start with [Writing a Rust door](../docs/guides/rust.md), or see
the [implementation plan](../docs/development/rust-implementation-plan.md)
and [verification record](VERIFICATION.md) for the current scope.

The [Rust API reference](../docs/reference/rust/index.md) covers session ownership,
display, input, binary transfers and shared files.

## Add OpenDoors to an application

Use Rust 1.100 or later and a native C toolchain. The tested minimum
series is 1.100 (FreeBSD patch release 1.100.1). We have no evidence for
earlier compilers yet. For an existing Cargo project, choose one source.

| Source | Command from the application directory |
| --- | --- |
| Local checkout | `cargo add --path /path/to/OpenDoors/rust/opendoors` |
| Git after the Rust workspace lands | `cargo add opendoors --git https://github.com/RealDeuce/OpenDoors` |
| crates.io after publication | `cargo add opendoors` |

For a reproducible Git dependency, append `--rev` with the reviewed commit.
The registry release is pending. See the [release checklist](RELEASING.md).

The default `bundled` feature compiles the static console library using
`cc`. It uses the canonical sources in a checkout and the staged sources in
a crate. The C build runs under Cargo's output directory. No separate SDK,
CMake, bindgen, or runtime OpenDoors DLL is required. Use a C99-capable
compiler and archiver on Unix. On Windows use the Visual Studio C++
tools and Windows SDK including rc.exe and cvtres.exe, or a matching
MinGW compiler with windres. For cross compilation select the C tools
using the target-specific CC and AR variables supported by `cc`. Set
`WINDRES` to override the MinGW resource compiler.

From this repository run the example with standard input attached.

```sh
cargo run --manifest-path rust/Cargo.toml --locked -p opendoors --example hello -- --local --silent
```

Cargo resolves the build dependencies in the usual way. Offline builds
require the locked versions of cc, find-msvc-tools and shlex in the cache.
The build script itself performs no downloads. The optional graphical
display is available through an installed SDK. Before distributing a
linked executable, review the [license and relinking notes](RELEASING.md#redistribution).

## Using an installed SDK

Use `cargo add opendoors --no-default-features` for system integration.
Both crates follow the same selection rules.

1. Setting either `OPENDOORS_PREFIX` or `OPENDOORS_LINK` explicitly selects
   an installed SDK, even if a dependency enables bundling. Invalid values
   or a missing SDK fail the build.
2. Otherwise any dependency enabling `bundled` selects the bundled library.
   Cargo unifies features across normal dependencies. Check
   `cargo tree -e features -i opendoors-sys` if selection is surprising.
3. With neither an override nor bundling, look for the installed shared
   library with pkg-config on native Unix. Windows and cross builds need
   an explicit absolute prefix.

Use a CMake installation of OpenDoors built for the same architecture,
operating system and runtime as the Rust target. The example uses the shared
library on FreeBSD or Linux. Build from this checkout.
Installed builds require the 6.4 ABI. Rebuild applications using 6.3
headers, especially on MinGW where the control block layout changed.

```sh
export OPENDOORS_PREFIX="$PWD/build/rust-sdk"
cmake -S . -B build/rust-native -DCMAKE_INSTALL_LIBDIR=lib \
  -DCMAKE_INSTALL_PREFIX="$OPENDOORS_PREFIX" -DBUILD_TESTING=OFF
cmake --build build/rust-native --parallel
cmake --install build/rust-native
export LD_LIBRARY_PATH="$OPENDOORS_PREFIX/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
cargo test --manifest-path rust/Cargo.toml --workspace --offline --locked
cargo run --manifest-path rust/Cargo.toml --offline --locked -p opendoors --example hello -- --local --silent
```

Use `OPENDOORS_LINK=static` for the static SDK. The default is `shared`.
For an explicit prefix the build script reads the matching metadata from
`lib/pkgconfig` or `lib64/pkgconfig`. Without a prefix a native Unix build
asks pkg-config to locate `opendoors-shared.pc` or `opendoors-static.pc`.
Cross builds and Windows require an absolute prefix. Use `DYLD_LIBRARY_PATH`
on macOS or add the SDK's `bin` directory to `PATH` on Windows for shared
library tests. Use console applications on Windows. Select an MSVC SDK for
MSVC and a matching MinGW runtime for GNU. Static MSVC with a static CRT
selects the extra `opendoors-static-mt` variant.

The Rust workspace and native SDK version independently. The raw crate
tracks the header version. The safe crate starts at 0.1 while its contract
is being exercised. The build script checks the SDK version, path and link
mode. Installed mode also checks the header and uses the target
Rust linker to resolve `od_send`, `od_reset_inactivity`,
`od_enable_unsolicited_output`, `od_set_telnet_binary_fallback` and
`od_get_telnet_binary` without executing a target program. Rebuild the SDK
from this revision if the check fails. Default bundled builds skip the
installed SDK checks. A successful link and native ABI tests are required to validate a
target. Keep the corresponding shared library on the runtime loader path.

## Target and runtime coverage

| Rust target | Native runtime and verification |
| --- | --- |
| `x86_64-unknown-freebsd` | FreeBSD Clang 21.1.8, Rust 1.100.1, system libc. Bundled, installed shared and installed static execution verified locally. |
| `x86_64-unknown-linux-gnu` | glibc, bundled and installed SDK tests on Ubuntu 24.04. |
| `aarch64-apple-darwin`, `x86_64-apple-darwin` | Apple system runtime. CI tests the native architecture selected by macos-latest. |
| `x86_64-pc-windows-msvc`, `i686-pc-windows-msvc` | Console, Visual Studio 2022, dynamic CRT. CI tests bundled, shared and static builds on both architectures. |
| `aarch64-unknown-linux-gnu` | glibc candidate. Untested. |
| `x86_64-pc-windows-gnu`, `i686-pc-windows-gnu` | MinGW candidates. Native archives, resources and C probes cross-compiled. Rust ABI and execution unverified. |

The build script recognizes the listed targets. Check the
[Rust workflow](https://github.com/RealDeuce/OpenDoors/actions/workflows/rust.yml)
for results on a specific revision. Windows x86 requires its Rust standard library already
on the runner. The verification script never installs a target. For Win32,
use the x86 Visual Studio developer environment, set `CARGO_BUILD_TARGET` to
`i686-pc-windows-msvc` and pass `--generator "Visual Studio 17 2022"
--architecture Win32`. For x64, use the corresponding x64 compilers and
`--architecture x64`. Static CRT builds also need the matching
`OPENDOORS_BUILD_MSVC_STATIC_MT=ON` library and remain untested.

If a binary links but cannot start, check the actual loader path for the
matching library. On Windows, use the import library and DLL from the same
SDK. If a pointer-size or version check fails, configure a fresh CMake tree
for the selected architecture and install into an empty prefix. Keep
`include/OpenDoor.h`, CMake version information, pkg-config files and
libraries together. Rebuild if a stale DLL or shared library has the same
ABI version. DOS and Windows GUI entry points remain native-only.

## Session ownership

Use one Rust application as the sole owner of OpenDoors. Keep the door on
one thread and pass `&mut Door` to code that needs it. The process has one
initialization attempt. Acquiring a session consumes that attempt even if
the owner is forgotten. Cargo's native links key and the shared raw crate
coordinate safe owners in a single dependency graph. Independently loaded
plugins must use the host's existing session. Mixing independent copies
of the wrapper or unmanaged C calls in one process is unsupported.

```rust
use opendoors::{Door, Result};

fn main() -> Result<()> {
    Door::builder().local().silent().run(|door| door.poll())
}
```

`run` returns to the BBS on success or failure and preserves a separate
cleanup error. For explicit shutdown use `init`, followed by `finish` or
`hangup`. Dropping the owner attempts cleanup. V6 can initiate shutdown
during input or kernel processing. The wrapper observes its before-exit
notification and stops entering the library. Some fatal V6 setup paths
call C exit directly and bypass Rust destructors. The wrapper sets the
critical initialization exit status to 1. Launch a separate process if the
host needs to survive such failures.

## Maintaining the bindings

Run `python3 rust/tools/verify.py` from the repository root with installed
CMake, Python 3.10+, Git, a C11 compiler, cached build dependencies and Rust
with rustfmt and Clippy. This creates
a disposable native build and SDK under `build/`, checks package discovery,
then runs an out-of-tree Cargo consumer, ABI checks, tests, lints and rustdoc.
It also tests Hello, Ski, Vote and the binary echo example, including
C/Rust file interoperability, Telnet STATUS changes and raw byte handling,
and verifies offline crate archives without publishing.
Use `--extended` for the eight-node contention test. Use `--local-display`
to compile the optional native display from installed dependencies. The
script keeps test sessions headless.

The V6 module is the sole boundary for native calls in the safe crate.
Each call has a safety comment describing its pointers, packing or callback
lifetime. Keep the portable test in `opendoors/tests/portable.rs` independent
of backend details. The verifier copies it into an external Cargo project.
The migration checklist in the plan describes when a second backend can
share this contract. No V7 interface is compiled today.

Only maintainers regenerating declarations need bindgen. Use bindgen 0.73.2
with a matching Clang and libclang. On FreeBSD the verified pair uses
`CLANG_PATH=/usr/local/llvm21/bin/clang` and
`LIBCLANG_PATH=/usr/local/llvm21/lib`. Both MinGW cross GCC tools and their
headers are needed to compare the two Windows architectures. The following
commands use only existing tools.

```sh
python3 rust/tools/bindings.py --check
python3 rust/tools/verify.py --bindings all
```

Omit `--check` on the first command to regenerate both files. Use
`--platform unix` or `--platform windows` for one family. Review changes to
packing, enum signedness, calling conventions and symbol availability.
`contract.tsv` assigns the complete public C inventory to the native-only,
raw or safe adapter layer. The test column names the current ABI
probe or native acceptance owner. Update the table when the C contract
changes. The array of hot-key function pointers is checked separately
because the native inventory omits it. A C compatibility macro aliases
`user_credit` to `user_net_credit`. Rust exposes both physical fields and
the ABI checker verifies the alias before inspecting their offsets.
