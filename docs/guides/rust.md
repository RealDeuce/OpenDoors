# Writing a Rust door

OpenDoors 6.4 has an optional Rust workspace under `rust/`. Use
`opendoors` for an application and `opendoors-sys` for direct C integration.
Both compile the native console library by default. Existing C examples,
native build commands and DOS toolchains remain independent of Cargo.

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
| `-t`, `--time MINUTES` | Native maximum of 1 through 1440 minutes. The builder also accepts zero to remove the cap. |
| `--silent` | Suppress the name prompt and request silent local presentation. |
| `--telnet-binary none`, `rx`, `tx` or `both` | Set the inherited Telnet BINARY fallback from the door's perspective. |
| `-h`, `--help` | Return `Error::HelpRequested`. The examples print `USAGE` and exit successfully. |

Later builder settings win, including the choice of local mode or a drop
file. Reject embedded NULs and out-of-range values. Program name and version
each fit 39 CP437 bytes. Drop-file paths fit 59 bytes and log paths 79.
Unix paths retain their bytes. Windows paths must be ASCII because the
native runtime uses narrow paths.

`user()`, `system()` and `terminal()` return owned snapshots. Use
`User::id` as an optional opaque byte key. `name_bytes()` preserves the
original field for legacy name-based lookup. BBSDEV names are UTF-8 even
on an IBM437 connection. Other legacy fields use CP437.

Query `time_remaining()` separately. The V6 signed minute counter saturates
at 32767, so `AtMaximum` cannot distinguish an unlimited session from a
distant deadline. With BBSDEV, the earlier of the launcher deadline and
the door's maximum time wins. A shorter door limit starts with a full
minute. Live balance changes require whole minutes and space for
the startup deduction. On exit V6 can add back the deduction when rewriting
[legacy drop files](door-information-formats.md). DOOR32.SYS and BBSDEV.DRP
are left unchanged. Inactivity settings use whole seconds through 32767,
with a warning no greater than the timeout. Use `Inactivity::DISABLED` to
disable it.

## Output and input

`print` accepts any Rust display value, including `format_args!`.
Percent signs and backticks are literal. `println` adds CR LF. The display
model uses CP437 cells. Strict mode rejects an unrepresentable string before
display. Replacement mode emits `?` for unavailable glyphs and U+FFFD for
malformed UTF-8 input. V6 converts outgoing CP437 to UTF-8 once when enabled.
The launcher can override the requested encoding. Control characters retain
their terminal effects. Use trusted display files and emulation streams.

| Operation | Destinations | Behavior |
| --- | --- | --- |
| `write_encoded` | Both, Remote | Counted CP437 including NUL, with native output conversion. |
| `write_emulated` | Both, Local | ANSI, AVATAR and BBS codes. Rejects NUL. Local-only changes leave a remote virtual screen alone. |
| `write_raw` | Remote | Counted bytes, no conversion. Telnet doubles IAC and frames lone CR in NVT mode. |
| `send_file` | Native display | An extensionless name selects an appropriate RIP, AVATAR, ANSI or plain file. |

Display calls cannot confirm delivery. On `Error::Timeout` from a raw send,
resume with exactly `SendError::unsent` before sending anything else. The
`accepted` count measures original input bytes. Keep CR and LF together in
one block. Use `None` for indefinite retries and zero for one attempt.

Cursor methods take zero-based row and column. Rectangles take inclusive
left, top, right and bottom coordinates. The active window may be smaller
than the BBS-reported dimensions. V6 boxes must fit within 80 by 25.
Snapshots are opaque and valid only in the session and dimensions that
created them. Check terminal capabilities before drawing. Ski includes
a plain-text path.

`read_event` returns both a key and its source. `read_key` discards the
source. V6 translates terminal sequences and remote NUL-prefixed scan
codes while preserving ordinary control keys. Local keyboard bytes use
CP437. Remote UTF-8 prefixes survive timeouts and local keyboard events.
Raw reads, native menus and paging
reject a pending Rust character. `clear_input` drops type-ahead and the
Rust decoder state.

`read_event_timeout` returns `Ok(None)` when the wait expires or the queue
is empty. A positive duration uses one absolute session deadline across
input and key translation. Fractional milliseconds round up. The largest
finite wait is 4294967294 ms. A zero wait selects `poll_event`. V6 may
still wait up to 250 ms between escape-sequence bytes during a poll.
For frame loops use a positive timeout and recalculate time to the same
frame boundary after each event. `read_line` supports backspace and
1 through 65534 encoded bytes, excluding the terminator. CR, LF and CRLF
each end one line. CR returns immediately. The next decoded read skips a
paired LF from that source, even across a timeout. Raw reads retain it.
Echo uses the CP437 display policy, so strict mode can reject an otherwise
valid UTF-8 character. Replacement mode echoes `?` and retains the original
character in the result.

`answer` waits for a printable ASCII choice ignoring case. Use `poll` between
stretches of work and `sleep` to yield cooperatively.

## Binary transfers

Use `door.read_raw(&mut buf, timeout)` for remote bytes before character
and key translation. It waits for the first byte, then takes as many
immediately available bytes as fit. An empty buffer returns zero. A timeout
before any progress gives `Error::Timeout`. After progress, use the count
and call again for the remainder. `None` waits indefinitely for the first
byte. `read_byte_timeout(duration)` distinguishes `Ok(None)` on timeout
from `Ok(Some(0))` for NUL.

Local sessions do not provide a remote stream. An incomplete decoded
character, a pending replay or an operator key blocks raw reads with
`Error::Unsupported` once there are no bytes to return. Resume with
`read_event` or explicitly discard queued input with `clear_input`.

Wrap the whole exchange, including retries, in
`door.with_unsolicited_output_disabled(|door| { ... })`. Nested scopes
restore the previous setting on success or error and attempt restoration
during panic unwinding. Restoring can deliver deferred time warnings or
operator requests and can end the session. If the exchange and restoration
both fail, `Error::Cleanup` contains both errors. Explicit writes, callbacks,
carrier checks, time limits and inactivity checks still apply.

For [Telnet connections](terminal-screen.md#telnet-connections), configure
`DoorBuilder::telnet_binary_fallback(TelnetBinary::Both)` only if the BBS
already negotiated both directions. The other choices are `None`, `Receive`
and `Transmit`. The last builder or argument setting overrides
`OPENDOORS_TELNET_BINARY` without changing the environment. This setting
does not initiate BINARY negotiation. `door.telnet_binary()?` returns
`None` on other transports. A Telnet snapshot gives the effective `mode`
and a `reported` flag that becomes true on a valid peer STATUS reply.
Input processing may change the mode. Raw reads still consume Telnet
commands and undo IAC escaping. NVT translation can change CR sequences
before a report arrives. On Windows, an inherited socket stays nonblocking
when control returns to the BBS.

Build the `binary` example with
`cargo build --manifest-path rust/Cargo.toml -p opendoors --example binary`.
Launch it through the BBS with a dedicated protocol client on a plain
socket or a known bidirectional BINARY connection. After `ODBIN1`, send a
two-byte big-endian length followed by up to 4096 bytes. The door echoes
one frame within a ten-second budget. It checks the mode after reads and
before write attempts. A later report cannot repair bytes already translated.

## Notifications and shared files

Opt in with `DoorBuilder::notifications`. Drain notifications after native
operations. The queue stores the oldest 32 events in order and appends an
overflow count for dropped events. It never runs application code inside
a native callback. Time messages replace native display of those messages.
The application must handle them, including inactivity warnings. Messages
are bounded to 160 CP437 bytes. Chat callbacks report start and end.
A failed carrier check with no native error can report disconnection.
An automatic exit during a call can instead return `SessionEnded`.
V6 reports `SessionEnded` even on time expiry. `TimeExpired` is reserved
for backends that can identify that cause. V6 exposes no reliable general
shutdown reason or Windows frame-thread subscription. Drain any remaining
facts before consuming the owner.

If the native log cannot start and supplies no OpenDoors error code,
`init()` returns `Error::Io` with the requested path. On Unix the error also
includes the system diagnostic.

Configure one registry path across all cooperating nodes. Use
`with_reservation` for short file operations. Flush changes and close
protected files inside the closure before returning. Prompt outside the closure. The
timeout governs ticket waiting. The underlying filesystem and initial
request can take additional time. A local session uses the single Local
identity regardless of its node number.

## Example data

Run the examples in an empty, disposable working directory. Vote and Ski
create persistent files there.

- Vote uses the same `vote.usr` and `vote.qst` records as C Vote, including
  exact caller-name bytes, 236-byte users and 664-byte questions. It uses
  `VOTE.SYN`, `VoteUsers`, `VoteQuestions` and `vote.log`. Use a common
  terminal encoding across nodes because question records carry no charset.
  Each file is replaced after a successful write. A failed question update
  attempts to undo the caller flag. V6 allows one outstanding ticket, so
  a crash can leave the two files inconsistent. Check any leftover `.new`
  file before restarting.
- Ski uses `ski-rust.syn` and `ski-rust.tsv`. The UTF-8 file begins with
  `SKI1` and LF, followed by at most 15 lines containing a decimal score,
  a tab, a player name and LF. The C game's ABI-dependent `skigame.dat`
  stays separate.

The [implementation plan](../development/rust-implementation-plan.md)
describes the V7 migration contract and the verification gates.
