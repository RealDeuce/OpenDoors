# C++20 API reference

[C++20 guide](../../guides/cpp.md) · [Display and input](terminal.md) · [Binary I/O and services](services.md)

Include `<opendoors.hpp>`. Public binding names are in `opendoors`.
The examples below use `std::chrono_literals` for time values.

## Door builder

`door::builder()` returns a `door_builder`. Each setting returns
`door_builder&` for chaining. String arguments are copied. Later settings
win, including the choice between local mode and a drop file.

| Setting | Effect |
| --- | --- |
| `program(name, version)` | Nonempty name and a version, each up to 39 CP437 bytes. |
| `local()`, `drop_file(path)` | Ignore launcher records or select a file or directory (59 bytes). Outside local mode `BBSDEV_DRP` takes precedence. |
| `silent(enabled = true)` | Suppress the name prompt and request silent presentation. |
| `node(int)`, `max_time(std::chrono::minutes)` | Default node 1–65535 and cap 1–1440 minutes. Zero minutes removes the cap. |
| `inactivity(inactivity_policy)` | Set the initial timeout and warning. |
| `text_encoding(encoding)`, `errors(encoding_errors)` | Choose `cp437` or `utf8` and `strict` (default) or `replace`. BBSDEV can override the charset. |
| `telnet_binary_fallback(telnet_binary)` | Set the inherited mode to `none`, `receive`, `transmit` or `both`. |
| `log_file(path)`, `registry(path)` | Activity log (79 bytes) and shared reservation registry. |
| `notifications(enabled = true)` | Queue [notifications](services.md#notifications) and take responsibility for time warnings. |
| `parse_args(argc, argv)` | Parse [launcher options](../../guides/cpp.md#launch-and-lifetime) starting at `argv[1]`. Help throws `errc::help_requested`. |

Names, versions and paths accept `std::string_view`. Avoid embedded NULs.
Use native path bytes on Unix and ASCII on Windows.

## Opening and closing

| Call | Contract |
| --- | --- |
| `builder.open()` | Return a noncopyable, nonmovable `door`. Pass it by reference on the opening thread. |
| `builder.run(work)` | Invoke `work(door&)`, check shutdown and return the result by value, or return `void` for a void callable. |
| `door.finish()`, `door.hangup()` | Return to the BBS or request disconnection. Both return `void`. |
| `door.poll()`, `door.sleep(duration)` | Service the kernel during computation or a delay. Both return `void`. |

Keep all guards within the lifetime of the door. Avoid concurrent or
reentrant calls and let the binding own native hooks and shutdown.

An invalid builder setting can be corrected before native startup. Once
startup begins the process has used its single attempt, even on failure.
Some fatal V6 startup paths still terminate the process. Run a door as a
separate program. A cooperative call can end the session and throw
`errc::session_ended`.

Call `finish()` to return to the BBS and report shutdown errors, including
failed drop-file writes. Use `hangup()` only to request disconnection.
Repeated cleanup is harmless. Scope exit also attempts cleanup and cannot
throw. If both `work` and cleanup fail in `builder.run(work)`, the
`application()` and `cleanup()` accessors on `opendoors::cleanup_error`
return exception pointers for `std::rethrow_exception`.

## Errors

Catch `opendoors::error` (derived from `std::runtime_error`). Its `code()`
is an `errc`, `operation()` is a borrowed string view and `native_code()`
is an optional integer.

| Category | `errc` values |
| --- | --- |
| Configuration and ownership | `invalid_argument`, `help_requested`, `already_initialized`, `wrong_thread`, `initialization` |
| Operations | `encoding`, `unsupported`, `timeout`, `native` |
| Session and cleanup | `disconnected`, `session_ended`, `cleanup` |

Catch [`send_error`](services.md#raw-transfers) before the base class to
retain progress on a failed write.

## Caller and clock

| `door` method | Result |
| --- | --- |
| `user()` | `user_info` with `name`, `alias`, `location`, `security`, `name_bytes` and optional `id`. |
| `system()` | `system_info` with `name`, `sysop` and `node`. |
| `terminal()` | `terminal_info` with `columns`, `rows`, `ansi`, `rip` and `charset`. |
| `connection()` | `connection::local`, `connected` or `disconnected`. |
| `time_remaining()`, `set_time_remaining(minutes)` | Read a `time_balance` or set whole `std::chrono::minutes`. |
| `inactivity()`, `set_inactivity(policy)` | Read or replace an `inactivity_policy{timeout, warning}`. |
| `reset_inactivity()` | Restart the inactivity timer after meaningful activity. |

`user()`, `system()` and `terminal()` return owned snapshots. Caller
`name` is UTF-8. Keep `name_bytes` for byte-exact legacy lookups and
treat the optional `id` as opaque. BBSDEV text is UTF-8 even on a CP437
terminal. Legacy fields use CP437. Check `connection()` for local,
connected or disconnected state.

`time_remaining()` returns a variant of whole minutes and
`opendoors::at_maximum`. At 32767 minutes V6 cannot distinguish unlimited
time from a distant deadline. A call such as `set_time_remaining(5min)` must leave room
for the startup deduction that V6 can add back to a writable
[drop file](../../guides/door-information-formats.md). DOOR32.SYS and BBSDEV.DRP
remain unchanged. The session cap also applies to the balance derived from a
BBSDEV deadline.

`door.set_inactivity({5min, 30s})` sets the timeout and warning interval.
Both are whole seconds, with the warning no greater than the timeout and
a maximum of 32767 seconds. Use `{}` to disable this timer.
