# Writing a Python door

The Python package is an unpublished candidate. It uses a private PyO3
extension built on the [safe Rust library](rust.md). The wheel includes
the OpenDoors console library. A wheel installation needs a matching
platform and GIL-enabled CPython 3.11 or later. See the
[verification record](https://github.com/RealDeuce/OpenDoors/blob/master/python/VERIFICATION.md)
for the combinations actually tested.

## Run Hello

Use a virtual environment. Point `WHEEL_DIR` at a directory containing
the appropriate candidate wheel, such as `build/python-dist` after
verification. The following command installs from that directory offline.

```sh
python -m pip install --no-index --only-binary=:all: --find-links "$WHEEL_DIR" opendoors
```

Save this script as `hello.py`.

```python
from opendoors import Door

with Door.from_args(name="Hello", version="1.0", errors="replace") as door:
    door.println(f"Hello, {door.user.name}!")
    door.println("Press any key to return to the BBS.")
    door.read_key()
```

Run `python hello.py --local --silent` in a terminal and press a key.
On Unix leave `OPENDOORS_LOCAL_DISPLAY` unset for interactive input.
If installation reports no compatible wheel, check the operating system,
architecture, Python implementation and ABI tag. To build from source,
see the [package README](https://github.com/RealDeuce/OpenDoors/tree/master/python).

## Configure the launcher

Launch a **fresh process for each caller**. Give the BBS an absolute path
to the virtual environment's Python executable and the script. Use a
writable working directory for the door's data. Select a launcher that
passes the caller's actual transport to the child.

| Launch | Example |
| --- | --- |
| BBSDEV | Have the BBS set `BBSDEV_DRP` to the full record path and run `/doors/env/bin/python /doors/hello.py`. |
| Legacy | Run `/doors/env/bin/python /doors/hello.py --drop /nodes/3/door.sys` with the configured I/O channel. |
| DOOR32 | Run `C:\Doors\env\Scripts\python.exe C:\Doors\hello.py -d C:\Node3\door32.sys` with the socket inherited. A file alone cannot transfer the socket. |

Use trusted BBS files and handles. `--local` ignores all drop files.
Otherwise `BBSDEV_DRP` takes precedence over a supplied path. The last
`-l`/`--local` or `-d`/`--drop` wins. `--silent` suppresses the local
name prompt and requests silent presentation. `-n`/`--node` supplies a
default from 1 to 65535. The launcher can override it. `-t`/`--time`
caps whole minutes through 1440, with zero disabling the cap.
`--telnet-binary` accepts `none`, `rx`, `tx` or `both` from the door's
perspective. Help exits with status 0 and invalid usage with status 2.

For custom arguments, parse the application's flags first.

```python
import argparse
from opendoors import Door

parser = argparse.ArgumentParser(add_help=False, allow_abbrev=False)
parser.add_argument("--title", default="Welcome")
options, remaining = parser.parse_known_args()
with Door.from_args(remaining, name="Greeting", version="1") as door:
    door.println(options.title)
```

Use `Door(local=True, silent=True)` to control startup directly. Options
include `drop`, `node`, `max_time`, `encoding`, `errors`, `registry`,
`log_file`, `notifications` and `telnet_binary`. Pass actual booleans for
`local`, `silent` and `notifications`. Parse configuration strings such as
`"false"` before constructing a door. Use `datetime.timedelta` for durations.
Paths accept path-like objects. V6 limits program name and
version to 39 CP437 bytes each, drop paths to 59 bytes and logs to 79
bytes. Use ASCII paths on Windows.

## Ownership and errors

Configure freely before entering a context. Native initialization consumes
the only attempt in the process, even if setup fails. Some fatal V6 setup
paths exit immediately and bypass Python cleanup. Keep long-lived hosts
in another process.

The [C API](windows.md#threads-and-serialized-api-access) permits
serialized thread handoff. The Rust owner stays on its original thread.
Keep all Python door operations there. Workers can use copied data and
send results back through a queue. Never use an inherited session after
fork, mix raw native calls with the package or open another session in a
subinterpreter. Free-threaded builds are outside the supported targets.

Context exit returns to the BBS, including on an exception. Call
`close()` to return early or `hangup()` to disconnect. Shutdown consumes
the owner. A body error and a cleanup error together produce an exception
group in that order. Avoid relying on garbage collection for shutdown.

Catch `DoorError` for toolkit failures. `OwnershipError` covers reentry,
wrong-thread access and closed sessions. `InitializationError` indicates
a returning startup failure. `SessionEnded` can occur during a kernel
call or input wait. Only more specific errors such as `Disconnected` or
`TimeExpired` identify a cause. `Unsupported` reports missing capabilities.
`NativeError.operation` names the failed operation and `NativeError.code`
gives the numeric OpenDoors error. Both remain in `args` in that order.
Validation, encoding, timeouts and file errors use Python's corresponding
built-in exceptions.

## Moving from C

| C concept | Python |
| --- | --- |
| Global caller and BBS fields | Read frozen snapshots from `door.user`, `door.system` and `door.terminal`. Use `user.id` as an optional opaque byte key. `user.name_bytes` supports legacy exact matching. |
| Time limits | `door.time_remaining` returns a whole-minute balance or `TimeRemaining.AT_MAXIMUM` for a saturated V6 counter. Assign a whole-minute duration. A legacy record may include a startup deduction on write-back. |
| Inactivity | Assign `Inactivity(timeout, warning)` to `door.inactivity`. Use whole seconds through 32767. Warning cannot exceed timeout. Zero disables the corresponding timer. |
| Text | `door.print(text)` and `door.println(text)` display literal strings. Format with f-strings. The latter appends CR LF. Control characters retain terminal effects. |
| Display files | `door.send_file(path)` selects an appropriate extension if omitted. `write_encoded` sends counted CP437 bytes to both displays or the remote caller. `write_emulated` interprets a trusted stream on both displays or locally and rejects NUL. |
| Screen | `cursor`, `set_cursor` and `cell` use zero-based row and column. `Rect(left, top, right, bottom)` has inclusive edges. Use `set_color`, `set_attribute`, `clear_screen`, `clear_line`, `draw_box`, `scroll`, `save_screen` and `restore_screen`. V6 boxes fit within 80 by 25. Saved screens require the same session and dimensions. |
| Kernel | Call `poll()` regularly during computation. Pass a finite, nonnegative `timedelta` to `door.sleep(duration)` to service the caller during delays. Read `connection` while active. |
| Hooks | Opt in with `notifications=True`. Drain ordered values with `drain_notifications()`. Display intercepted time messages yourself. A full queue reports dropped events. Drain after automatic shutdown before context exit. |

BBSDEV caller names use UTF-8 even on CP437 terminals. The display still
uses CP437 cells. An explicit BBSDEV encoding overrides the default.
Strict output rejects unavailable characters before writing. With
`errors="replace"` outgoing substitutions use question marks and malformed
UTF-8 input uses U+FFFD. Let the library perform wire conversion once.

## Read input and exchange bytes

`read_key()` returns a key with a `kind`, a character for ordinary keys
and a number for function or unknown extended keys. `read_event()` also
preserves local or remote origin. Both calls wait indefinitely when the
timeout is omitted or `None`. Only a finite timeout can return `None`.
A zero duration polls once. Positive durations round up to milliseconds
through 4294967294. V6 may wait up to 250 ms between escape
bytes on a zero poll. Use a positive remaining budget for each game frame.

A partial character can make `key_pending()` true. Complete it before
raw reads, native menus or paging. `clear_input()` discards pending bytes.
`read_line(max_bytes)` edits and echoes up to 1–65534 encoded bytes.
CR, LF and CRLF each end one line. A CR returns immediately. The next
decoded read skips a paired LF from the same source. Raw reads still
receive every byte.
`answer(choices)` waits for a printable ASCII choice without echo.
`menu(path, choices)` returns `None` if the file cannot open.
`page_sysop()` starts the native page prompt. Native prompts, emulated
display pauses and reservation acquisition can delay Python signal
handling. Ordinary event waits, sleep and raw transfers return to Python
between bounded waits.

Use `with door.suppress_unsolicited_output():` around an entire protocol
exchange. Enter and exit each scope on the owner thread in nesting order.
An exit attempted from another thread or inside a reservation raises
`OwnershipError` and leaves the scope available for normal owner cleanup.
`read_raw(size, timeout)` waits for a first byte, drains up to
64 KiB and raises `TimeoutError` on expiry. `write_raw(data, timeout)`
returns the source byte count. On `SendError` inspect `accepted` and
`__cause__`. After timeout retry precisely `unsent` before other writes.
Keep CR LF together. Check `door.telnet_binary` for effective directions
and STATUS provenance after reads. IAC escaping remains active.
Use `reset_inactivity()` after meaningful completed protocol activity.

## Try the examples

The [scripts](https://github.com/RealDeuce/OpenDoors/tree/master/python/examples)
are standalone consumers. Run them in a disposable working directory.
Trivia needs the standard `sqlite3` module. It records scores for known
IDs in `trivia.sqlite` and offers guest play otherwise.

Vote shares the [Rust and C records](rust.md#example-data) and Ski uses the
Rust scores. Give simultaneous callers distinct remote nodes. All local
sessions have the same reservation identity. Use the same `registry`
across nodes. Pass a short synchronous callable to
`with_reservation(name, work, timeout)`. Finish the work and close files
inside the callable. A generator or coroutine would run after the ticket
was released. Keep door calls outside the reservation. V6 allows
one ticket, so a crash between Vote's two file replacements can require
manual repair. Inspect leftover `.new` files before restarting.
Set `log_file` to use `door.log(message)`. Binary requires a dedicated
ODBIN1 client and bidirectional BINARY on Telnet.
