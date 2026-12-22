# Writing a Rust door

OpenDoors 6.4 has an optional Rust workspace under `rust/`. Use
`opendoors` for an application and [`opendoors-sys`](../reference/rust/sys.md)
for direct C integration.
Both compile the native console library by default. Existing C examples,
native build commands and DOS toolchains remain independent of Cargo.

For method signatures and return values, see the [Rust API reference](../reference/rust/index.md).

## Add the dependency

Use Rust 1.100 or later and a C toolchain for the target. On Windows
include the Windows SDK resource tools for MSVC or windres for MinGW.
From an existing project, point Cargo at a local checkout.

```sh
cargo add --path /path/to/OpenDoors/rust/opendoors
```

When the Rust workspace is available on GitHub, use
`cargo add opendoors --git https://github.com/RealDeuce/OpenDoors`.
After the first crates.io release, use `cargo add opendoors`.
The default build links OpenDoors statically. It does not require an SDK,
CMake, or a separate OpenDoors shared library at runtime. Cargo needs
its normal access to the build dependencies or a populated offline cache.

To run the included Hello from the OpenDoors repository, use

```sh
cargo run --manifest-path rust/Cargo.toml --locked -p opendoors --example hello -- --local --silent
```

On Unix, leave `OPENDOORS_LOCAL_DISPLAY` unset for interactive input.

## Write a door

Put the following in the application's `src/main.rs` and run
`cargo run -- --local --silent` from the application directory.

```rust
use opendoors::{Door, EncodingErrors, Error, Result, USAGE};

fn main() -> Result<()> {
    let builder = Door::builder()
        .program("Hello", env!("CARGO_PKG_VERSION"))
        .encoding_errors(EncodingErrors::Replace);
    let builder = match builder.parse_args() {
        Err(Error::HelpRequested) => {
            println!("Hello {USAGE}");
            return Ok(());
        }
        result => result?,
    };
    builder.run(|door| {
        let user = door.user()?;
        door.println(format_args!("Hello, {}!", user.name))?;
        door.println("Press any key to return to the BBS.")?;
        door.read_key()?;
        Ok(())
    })
}
```

## Installed libraries

For a system package or the optional graphical display use
`cargo add opendoors --no-default-features`. Native Unix builds discover
the shared SDK with pkg-config. Set `OPENDOORS_PREFIX` to the absolute
SDK prefix for Windows, cross builds or a private installation. Set
`OPENDOORS_LINK=static` for an installed static library. Either variable
selects the installed SDK even if another dependency enables bundling.

Use a 6.4 SDK with the correct architecture and runtime for the Rust target.
The 6.3 ABI is incompatible. In installed mode Cargo checks the declarations and
links a small target program without running it. The default static bundle
skips SDK discovery and this probe. For shared linking, make the matching
library visible to the runtime
loader. Use the SDK's bin directory on Windows and lib directory on Unix.
See the [Rust workspace guide](https://github.com/RealDeuce/OpenDoors/tree/master/rust)
for platform coverage and redistribution considerations.

## Session ownership

One process hosts one session, owned on one thread. Pass `&mut Door` to
application functions. The builder validates data before claiming the
only initialization attempt. The claim remains consumed on native failure,
shutdown, unwinding or a forgotten owner. Do not operate the same native
instance through another wrapper, plugin or raw API in parallel.

`run` returns to the BBS on success and on application error. A simultaneous
cleanup error is preserved in `Error::Cleanup`. Use `init` and a consuming
`finish` or `hangup` to choose explicitly. Drop attempts cleanup without
reporting errors. V6 can exit the process on fatal startup errors and
bypass Rust destructors. Run doors in separate processes. Use trusted
launcher files and inherited handles intended for the door.

## Startup and caller data

`parse_args` reads the process arguments. `args` accepts an iterator
excluding the executable name. These methods implement a portable subset
in Rust. The native configuration parser, platform switches, personalities
and GUI hooks are available at the raw layer.

| Option | Effect |
| --- | --- |
| `-l`, `--local` | Ignore drop files, including BBSDEV_DRP, and run locally. |
| `-d`, `--drop PATH` | Supply a native file or directory path. A launcher BBSDEV_DRP takes precedence. |
| `-n`, `--node NUMBER` | Default node, 1 through 65535. A BBS record or node environment setting may override it. |
| `-t`, `--time MINUTES` | Native maximum of 1 through 1440 minutes. Zero removes the cap. |
| `--silent` | Suppress the name prompt and request silent local presentation. |
| `--telnet-binary none`, `rx`, `tx` or `both` | Set the inherited Telnet BINARY fallback from the door's perspective. |
| `-h`, `--help` | Return `Error::HelpRequested`. The examples print `USAGE` and exit successfully. |

Later builder settings win, including the choice of local mode or a drop
file. Reject embedded NULs and out-of-range values. Program name and version
each fit 39 CP437 bytes. Drop-file paths fit 59 bytes and log paths 79.
Unix paths retain their bytes. Windows paths must be ASCII because the
native runtime uses narrow paths.

Read the caller with `door.user()?` and keep the optional ID opaque.
See [caller and clock](../reference/rust/index.md#caller-and-clock) for
the snapshot fields and live time limits.

## Output and input

`door.println` accepts `format_args!`. Use `door.read_event()?` to keep the
key source or `door.read_key()?` when only the key matters. Ski demonstrates
[timed input and screen updates](../reference/rust/terminal.md).

## Binary transfers

Build the `binary` example with
`cargo build --manifest-path rust/Cargo.toml -p opendoors --example binary`.
Launch it through the BBS with a dedicated [ODBIN1 client](examples.md#binary).
See [raw transfers](../reference/rust/services.md#raw-transfers) for retry
semantics and output suppression.

## Notifications and shared files

Enable `notifications()` only if your door displays intercepted warnings.
For Vote and Ski, finish all protected I/O inside the
[reservation closure](../reference/rust/services.md#shared-files).

## Example data

Run the [Rust examples](https://github.com/RealDeuce/OpenDoors/tree/master/rust/opendoors/examples)
in a disposable working directory. Vote and Ski use the [shared example
formats](examples.md) for records, scores and reservation names.

The [implementation plan](../development/rust-implementation-plan.md)
describes the V7 migration contract and the verification gates.
