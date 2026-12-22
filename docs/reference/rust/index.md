# Rust API reference

[Rust guide](../../guides/rust.md) · [Display and input](terminal.md) · [Binary I/O and services](services.md) · [Raw C bindings](sys.md)

The safe `opendoors` crate exports the names below. `Result<T>` means
`std::result::Result<T, Error>` and durations are `std::time::Duration`.
For native integration see [`opendoors-sys`](sys.md).

## DoorBuilder

`Door::builder()` returns a `DoorBuilder`. The following setters consume
and return the builder. Later settings win.

| Method | Effect |
| --- | --- |
| `program(name, version)` | Supply a nonempty name and a version. Each implements `Into<String>` and fits 39 CP437 bytes. |
| `local()`, `drop_file(path)` | Ignore launcher files or select a native file or directory (59 bytes). Outside local mode `BBSDEV_DRP` takes precedence. |
| `silent()` | Suppress the name prompt and request silent presentation. |
| `node(u16)`, `max_time(Duration)` | Default node 1–65535 and cap 1–1440 whole minutes. Zero duration removes the cap. |
| `inactivity(Inactivity)`, `inactivity_timeout(Duration)` | Set both timers or use a ten-second warning when the limit exceeds ten seconds, otherwise no warning. |
| `encoding(Encoding)`, `encoding_errors(EncodingErrors)` | Select `Cp437` or `Utf8`, and `Strict` (default) or `Replace`. Explicit BBSDEV encoding wins. |
| `telnet_binary_fallback(TelnetBinary)` | Set inherited BINARY directions for [Telnet](services.md#telnet). |
| `log_file(path)`, `registry(path)` | Activity log (79 bytes maximum) and shared reservation registry. |
| `notifications()` | Queue [notifications](services.md#notifications) and take over time warnings. |

Builder paths implement `Into<PathBuf>`. Use native bytes on Unix and ASCII
on Windows. Avoid embedded NULs. `parse_args()` reads process arguments.
`args(iter)` takes an `IntoIterator` of items convertible into `OsString`,
excluding the executable name. Both return `Result<DoorBuilder>`.
See [launcher options](../../guides/rust.md#startup-and-caller-data).
On `Error::HelpRequested`, print `USAGE`.

## Ownership and shutdown

| Call | Result |
| --- | --- |
| `builder.init()` | `Result<Door>`. Own the only session on the opening thread. |
| `builder.run(application)` | `Result<T>`. Call `FnOnce(&mut Door) -> Result<T>` and check shutdown. |
| `door.finish()`, `door.hangup()` | Consume the owner and return `Result<()>`. Return to the BBS or disconnect. |
| `door.poll()`, `door.sleep(duration)` | `Result<()>`. Service the kernel during work or a delay. |
| `door.reset_inactivity()` | `Result<()>`. Restart the idle timer after meaningful activity. |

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
| `user()` | `User` with `name`, `alias`, `location`, `security` and `id: Option<UserId>`. |
| `system()` | `SystemInfo` with `name`, `sysop` and `node`. |
| `terminal()` | `Terminal` with `columns`, `rows`, `ansi`, `rip` and `encoding`. |
| `connection()` | `Connection::Local`, `Connected` or `Disconnected`. |
| `time_remaining()`, `set_time_remaining(Duration)` | `TimeRemaining::Finite(Duration)` or `AtMaximum` on read, `()` on write. |
| `inactivity()`, `set_inactivity(Inactivity)` | `Inactivity` on read, `()` on write. Construct with `Inactivity::new(timeout, warning)`. |

`UserId::as_bytes()` and `User::name_bytes()` borrow byte slices.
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
