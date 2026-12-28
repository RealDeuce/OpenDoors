# opendoors

The `local-display` feature enables bundled operator windows in the
6.6.0 development tree. Use C17 with atomics, X11 headers on Linux or
FreeBSD, or GDI on Windows. Set `OPENDOORS_LOCAL_DISPLAY=window` at
runtime. macOS text windows require the separate Quartz helper.

A Rust 2021 interface for writing a BBS door. Use Rust 1.100+
and a native C compiler with the platform SDK. On Windows include
the resource tools. Run `cargo add opendoors` in your application.
The default `bundled` feature builds and statically links OpenDoors 6.6.
Use `--no-default-features` to discover an installed SDK instead.
Setting `OPENDOORS_PREFIX` or `OPENDOORS_LINK` selects an installed SDK
even when bundling is enabled. See the
[workspace guide](https://github.com/RealDeuce/OpenDoors/tree/master/rust)
for linking, platform support and redistribution notes.

Enable `async` for `AsyncDoor` with any executor. Only an async session
starts a worker. The ordinary `Door` interface remains synchronous.
See the [async guide](https://realdeuce.github.io/OpenDoors/guides/rust/#async-sessions).

The optional `binding` feature supplies `opendoors::binding::Session`
for language bindings whose context managers span calls. It owns a door
and a stack of resources, including windows, popups and reservations.
Rust applications can use the regular `Door` methods directly.

Run this example with `cargo run -- --local --silent`.

```rust,no_run
use opendoors::{Door, Error, Result, USAGE};

fn main() -> Result<()> {
    let builder = Door::builder().program("Hello", "1.0");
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
        door.read_key()?;
        Ok(())
    })
}
```

Use one session per process. Keep all operations on its owning thread.
Use trusted launcher records and a separate working directory for each
installation. Fatal native startup errors may exit the process. See the
Hello, Vote and Ski examples for interactive input, shared data and timed
frames. Use a disposable working directory when testing.

The `terminal` example reports the active graphics modes, encoding and
framing, prints a colored heading when supported and waits for a key
until a session deadline. Run it with `cargo run --example terminal -- --local --silent`.

For a remote byte protocol, see the `binary` example. It uses
`with_unsolicited_output_disabled`, `read_raw` and resumable `write_raw`.
Telnet framing still applies. Configure the inherited BINARY directions
with `telnet_binary_fallback` and inspect them with `telnet_binary`. On
Unix and Windows the BBS receives its socket back in nonblocking mode.

Licensed under LGPL-2.0-or-later. The distributed LICENSE contains the
repository's LGPL 2.1 text. OpenDoors is based on Brian Pirie's toolkit.
