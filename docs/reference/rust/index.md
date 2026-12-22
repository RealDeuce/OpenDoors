# Rust API reference

[Rust guide](../../guides/rust.md) · [Display and input](terminal.md) · [Binary I/O and services](services.md) · [Raw C bindings](sys.md)

The safe `opendoors` crate exports the names below. `Result<T>` means
`std::result::Result<T, Error>` and durations are `std::time::Duration`.
Examples assume `use opendoors::*;` and a function returning `Result<()>`.
In session examples, `door` is the `&mut Door` passed to
[`DoorBuilder::run`](DoorBuilder-run.md).

For native integration see [`opendoors-sys`](sys.md).

## DoorBuilder

[`Door::builder()`](Door-builder.md) returns a `DoorBuilder`. The following setters consume
and return the builder. Later settings win.

| Method | Effect |
| --- | --- |
| [`program(name, version)`](DoorBuilder-program.md) | Supply a nonempty name and a version. Each implements `Into<String>` and fits 39 CP437 bytes. |
| [`local()`](DoorBuilder-local.md), [`drop_file(path)`](DoorBuilder-drop_file.md) | Ignore launcher files or select a native file or directory (59 bytes). Outside local mode `BBSDEV_DRP` takes precedence. |
| [`silent()`](DoorBuilder-silent.md) | Suppress the name prompt and request silent presentation. |
| [`node(u16)`](DoorBuilder-node.md), [`max_time(Duration)`](DoorBuilder-max_time.md) | Default node 1–65535 and cap 1–1440 whole minutes. Zero duration removes the cap. |
| [`inactivity(Inactivity)`](DoorBuilder-inactivity.md), [`inactivity_timeout(Duration)`](DoorBuilder-inactivity_timeout.md) | Set both timers or use a ten-second warning when the limit exceeds ten seconds, otherwise no warning. |
| [`encoding(Encoding)`](DoorBuilder-encoding.md), [`encoding_errors(EncodingErrors)`](DoorBuilder-encoding_errors.md) | Select `Cp437` or `Utf8`, and `Strict` (default) or `Replace`. Explicit BBSDEV encoding wins. |
| [`telnet_binary_fallback(TelnetBinary)`](DoorBuilder-telnet_binary_fallback.md) | Set inherited BINARY directions for [Telnet](services.md#telnet). |
| [`log_file(path)`](DoorBuilder-log_file.md), [`registry(path)`](DoorBuilder-registry.md) | Activity log (79 bytes maximum) and shared reservation registry. |
| [`notifications()`](DoorBuilder-notifications.md) | Queue [notifications](services.md#notifications) and take over time warnings. |

Builder paths implement `Into<PathBuf>`. Use native bytes on Unix and ASCII
on Windows. Avoid embedded NULs. [`parse_args()`](DoorBuilder-parse_args.md) reads process arguments.
[`args(iter)`](DoorBuilder-args.md) takes an `IntoIterator` of items convertible into `OsString`,
excluding the executable name. Both return `Result<DoorBuilder>`.
See [launcher options](../../guides/rust.md#startup-and-caller-data).
On `Error::HelpRequested`, print `USAGE`.

## Ownership and shutdown

| Call | Result |
| --- | --- |
| [`builder.init()`](DoorBuilder-init.md) | `Result<Door>`. Own the only session on the opening thread. |
| [`builder.run(application)`](DoorBuilder-run.md) | `Result<T>`. Call `FnOnce(&mut Door) -> Result<T>` and check shutdown. |
| [`door.finish()`](Door-finish.md), [`door.hangup()`](Door-hangup.md) | Consume the owner and return `Result<()>`. Return to the BBS or disconnect. |
| [`door.poll()`](Door-poll.md), [`door.sleep(duration)`](Door-sleep.md) | `Result<()>`. Service the kernel during work or a delay. |
| [`door.reset_inactivity()`](Door-reset_inactivity.md) | `Result<()>`. Restart the idle timer after meaningful activity. |

Validation precedes the single native attempt. Initialization failure
after that point, shutdown and unwinding all consume the attempt. Drop
tries to finish without reporting errors. Some fatal V6 startup failures
terminate the process and bypass destructors.

## Errors

`Error` is non-exhaustive. Match the variants relevant to your operation
and leave a fallback arm.

| Variant | Meaning |
| --- | --- |
| `HelpRequested`, `InvalidParameter(name)`, `Encoding` | Launcher help, invalid argument or failed conversion. |
| `AlreadyInitialized`, `Initialization` | Process already claimed or startup failed. |
| `SessionEnded`, `Disconnected`, `TimeExpired` | Shutdown, observed caller loss or known expiry. V6 can only report `SessionEnded` for expiry. |
| `NoAnsi`, `Unsupported(feature)`, `Timeout` | Missing screen capability, unsupported operation or expired wait. |
| `Native { operation, code }`, `Io(error)` | Native diagnostic or an `io::Error`. |
| `Cleanup { application, cleanup }` | Both the operation and cleanup failed. Each field holds a boxed `Error`. |

[Raw writes](services.md#raw-transfers) return a `SendError` containing
the error and progress.

## Caller and clock

These `Door` methods borrow `&mut self` and return `Result<T>` with the
success type shown.

| Call | Success value |
| --- | --- |
| [`user()`](Door-user.md) | `User` with `name`, `alias`, `location`, `security` and `id: Option<UserId>`. |
| [`system()`](Door-system.md) | `SystemInfo` with `name`, `sysop` and `node`. |
| [`terminal()`](Door-terminal.md) | `Terminal` with `columns`, `rows`, `ansi`, `rip` and `encoding`. |
| [`connection()`](Door-connection.md) | `Connection::Local`, `Connected` or `Disconnected`. |
| [`time_remaining()`](Door-time_remaining.md), [`set_time_remaining(Duration)`](Door-set_time_remaining.md) | `TimeRemaining::Finite(Duration)` or `AtMaximum` on read, `()` on write. |
| [`inactivity()`](Door-inactivity.md), [`set_inactivity(Inactivity)`](Door-set_inactivity.md) | `Inactivity` on read, `()` on write. Construct with [`Inactivity::new(timeout, warning)`](Inactivity-new.md). |

[`UserId::as_bytes()`](UserId-as_bytes.md) and [`User::name_bytes()`](User-name_bytes.md) borrow byte slices.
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
[legacy drop files](../../guides/door-information-formats.md). DOOR32.SYS and BBSDEV.DRP
are left unchanged. Inactivity settings use whole seconds through 32767,
with a warning no greater than the timeout. Use `Inactivity::DISABLED` to
disable it.
