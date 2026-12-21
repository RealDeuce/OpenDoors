# Writing a C++ door

Use C++20, exceptions and the hosted SDK built from this revision. The
binding is header-only. Your application still links one OpenDoors C
library. There is no separate C++ library or runtime service to install.
The existing [C interface](programming-tutorial.md) remains available to
older C++ and DOS programs.

## Build Hello

Save this as `hello.cpp` in a new directory.

```cpp
#include <opendoors.hpp>
#include <iostream>

int main(int argc, char** argv)
try {
    auto door = opendoors::door::builder()
        .program("Hello", "1.0")
        .parse_args(argc, argv)
        .open();
    auto user = door.user();
    door.println("Hello, " + user.name + "!");
    door.println("Press any key to return to the BBS.");
    door.read_key();
    door.finish();
    return 0;
} catch (const opendoors::error& e) {
    if (e.code() == opendoors::errc::help_requested) {
        std::cout << "Usage: hello [--local | --drop PATH] [--silent]\n";
        return 0;
    }
    std::cerr << e.what() << '\n';
    return 1;
}
```

Place this `CMakeLists.txt` beside it.

```cmake
cmake_minimum_required(VERSION 3.20)
project(Hello LANGUAGES CXX)
set(variant Static)
if(WIN32)
    set(variant StaticConsole)
endif()
find_package(OpenDoors 6.4 CONFIG REQUIRED COMPONENTS ${variant})
add_executable(hello hello.cpp)
target_compile_features(hello PRIVATE cxx_std_20)
target_link_libraries(hello PRIVATE OpenDoors::${variant})
```

[Build and install the SDK](building.md), then point CMake at its prefix.

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/sdk
cmake --build build --config Release
./build/hello --local --silent
```

Multi-configuration generators put the executable under `build/Release`.
Use a terminal for local input. On Windows choose the console component
so the program uses ordinary `main`. For dynamic linking substitute
`Shared` and `SharedConsole`. For a separately built MSVC static CRT
library use `StaticMTConsole` and the matching `MultiThreaded` runtime.
Keep headers, architecture, calling conventions, configuration and CRT
consistent. When distributing a shared build, make the matching DLL or
shared object available to the loader. For static distribution retain
the application objects and build instructions for relinking. Include
the applicable notices and license from the SDK.

The tests target recent Clang with libc++, GCC with libstdc++, Apple
Clang, MSVC and MinGW-w64. See the [implementation plan](../development/cpp-implementation-plan.md)
for local evidence and outstanding platforms. Basic output works without
the optional C++20 formatting library. If a header or transport symbol is
missing, check the cached package directory, include search order and
loaded library. Start with a fresh build directory after switching SDKs.

## Launch and lifetime

The builder copies strings. Set defaults before `parse_args`. Later
settings win, including the choice between local mode and a drop file.
Arguments with values use a separate word.

| Option | Effect |
| --- | --- |
| `--local`, `-l` | Ignore drop files and BBSDEV_DRP. |
| `--drop PATH`, `-d PATH` | Select a native file or directory. The launcher's BBSDEV_DRP takes precedence. |
| `--silent` | Suppress the name prompt and request silent presentation. |
| `--node N`, `-n N` | Set a default node from 1 to 65535. Native launcher data can override it. |
| `--time N`, `-t N` | Cap the session at 1 to 1440 minutes. Zero removes the cap. |
| `--telnet-binary MODE` | Set the fallback to `none`, `rx`, `tx` or `both`, from the door's perspective. |
| `--help`, `-h` | Raise `errc::help_requested` so the application controls usage and exit status. |

Only use trusted launcher records and inherited descriptors. Program name
and version each fit 39 CP437 bytes. Drop and log paths have limits of 59
and 79 bytes. Use native path bytes on Unix and ASCII paths on Windows.
Embedded NULs in these settings are invalid.

Use one session per process, owned by a single application module. Keep
the noncopyable, nonmovable door on its opening thread. Pass it by
`opendoors::door&`, and keep all guards within its lifetime. Avoid
concurrent or reentrant calls. All C++ names are under `opendoors`.
The umbrella header also includes [OpenDoor.h](../reference/api/index.md),
so the original global C declarations and compatibility macros remain
visible. Leave the lifecycle, hooks and control structure to the binding.
Independent plugins or another binding cannot coordinate initialization
through the C++ inline state.

An invalid builder setting can be corrected before native startup. Once
startup begins the process has used its single attempt, even on failure.
Some fatal V6 startup paths still terminate the process. Run a door as a
separate program. Returning failures throw `opendoors::error`. Inspect
`code()`, `operation()` and the optional `native_code()`. A cooperative
call can end the session and throw `errc::session_ended`.

Call `finish()` to return to the BBS and report shutdown errors, including
failed drop-file writes. Use `hangup()` only to request disconnection.
Repeated cleanup is harmless. Scope exit also attempts cleanup and cannot
throw. When two failures matter, `builder.run(work)` passes a door reference
to the callable and performs checked cleanup. If both fail, the
`application()` and `cleanup()` accessors on `opendoors::cleanup_error`
return exception pointers for `std::rethrow_exception`.

## Caller and clock

`user()`, `system()` and `terminal()` return owned snapshots. Caller
`name` is UTF-8. Keep `name_bytes` for byte-exact legacy lookups and
treat the optional `id` as opaque. BBSDEV text is UTF-8 even on a CP437
terminal. Legacy fields use CP437. Check `connection()` for local,
connected or disconnected state.

`time_remaining()` returns a variant of whole minutes and
`opendoors::at_maximum`. At 32767 minutes V6 cannot distinguish unlimited
time from a distant deadline. `set_time_remaining(5min)` reserves room
for the startup deduction that V6 can add back to a writable
[drop file](door-information-formats.md). DOOR32.SYS and BBSDEV.DRP
remain unchanged. The session cap also applies to the balance derived from a
BBSDEV deadline. With `using namespace std::chrono_literals;` in application scope,
`door.set_inactivity({5min, 30s})` sets the timeout and warning interval.
Both are whole seconds, with the warning no greater than the timeout and
a maximum of 32767 seconds. Use `{}` to disable this timer.

## Display and input

`print` and `println` borrow UTF-8 text for the call. A single argument
is literal, including braces, backticks and percent signs. Newline bytes
are preserved. Each `println` appends CR LF. With checked standard-library
formatting, `door.println("Hello, {}!", user.name)` is also available.
V6 screen cells are CP437. The binding converts before display and the
native library converts once for UTF-8 terminals. Strict mode rejects
invalid or unrepresentable text before any output. Choose
`.errors(opendoors::encoding_errors::replace)` on the builder for lossy
display. Use `to_utf8` and `from_utf8` for counted file data.

`write_encoded` accepts CP437 bytes including NUL for both destinations
or the remote side alone. `write_emulated` accepts a NUL-free emulation
stream for both or local display alone. Use `send_file` for native display
file selection. Successful display calls cannot confirm remote delivery.
Check terminal capabilities before drawing. Use zero-based row and column
for `set_cursor` and `cell`. Rectangles are inclusive in left, top, right,
bottom order. Use `set_color`, `draw_box`, `scroll` and `clear_screen` on
capable terminals. Restore a `save_screen()` result only on its original
door with unchanged dimensions.

`read_key()` returns a variant of `char32_t` and `opendoors::extended_key`.
`read_event()` also gives the local or remote source. An empty optional
from `poll_event()` or `read_event_for(100ms)` means no complete event.
NUL is a character. Disconnects and native failures raise exceptions.
Positive fractional waits round up to milliseconds. Negative, nonfinite
and oversized waits fail. Zero polls, though V6 can still spend time
recognizing an escape sequence. A fragmented remote UTF-8 character
survives a timeout or local key. `key_pending()` is a hint and
`clear_input()` discards queued and partially decoded input.

`read_line(30)` edits up to 30 terminal bytes and returns UTF-8.
CR, LF and a CR LF pair each end one line. Raw reads preserve a following LF.
`answer("YN")` accepts either case. Use `poll()` in long calculations
and `sleep(50ms)` for cooperative delays. Use a steady clock and keep
one deadline through all keys in a frame, as in Ski. There is no
background kernel thread.

## Binary transfers

Keep a named `auto quiet = door.suppress_unsolicited_output();` guard
across the whole exchange, including retries. Suppression nests. Call
`quiet.restore()` to observe deferred warnings or shutdown. In a catch
block use `quiet.restore(std::current_exception());` followed by
`throw;` to preserve both failures. The destructor attempts restoration
on every exit.

Use `read_raw` with a writable byte span and `write_raw` with a const
byte span on a remote stream. Omit the timeout to wait indefinitely or
pass zero to poll. Empty buffers transfer zero bytes. Reads block for
the first byte and then drain available bytes, so a frame can take
several calls. Timeout before progress raises `errc::timeout`. Finish
decoding or deliberately clear pending input before switching to raw
reads. Reset inactivity after meaningful protocol progress.

On a failed write, catch `opendoors::send_error`. Its `accepted()` counts
original bytes even when the wire representation expands. Keep the
original storage alive and retry only `pending.subspan(e.accepted())`
before sending any new data. Bound retries by an overall deadline.

Raw transfers still use Telnet framing, including doubled IAC and NVT
CR handling. `telnet_status()` is empty off Telnet. Its `mode` gives the
effective directions and `reported` indicates a peer STATUS report.
The launcher fallback describes inherited state and does not negotiate
it. Check again after reads. Binary sends the six bytes `ODBIN1` and
echoes one frame with a two-byte big-endian length and at most 4096
payload bytes. It requires both Telnet BINARY directions on Telnet.

## Shared files and notifications

Set `.registry("VOTE.SYN")` before opening. Use a short scope for
`auto lock = door.reserve("VoteUsers", 2s);`. All nodes must use the same
registry and names. A name takes 1 to 31 printable ASCII bytes. V6 allows
one outstanding request. Close files before `lock.release()`, and keep
prompts outside the scope. A timed-out request is cancelled. Release
also runs on scope exit. Configure `log_file` before using `log`. Use
`page_sysop()` for paging and `menu(path, choices)` for a hotkey menu.
A missing menu returns an empty optional.

Opt in with `.notifications()` to intercept time messages and receive
chat, observed disconnect and shutdown events. Your door must display
intercepted warnings. Drain regularly with `drain_notifications()` on
the owner thread, including after shutdown. The queue holds 32 entries
with up to 160 message bytes each. Overflow reports the dropped count.

Vote shares the [example formats](rust.md#example-data) with C Vote.
Keep the same terminal encoding across nodes for stored questions and
answers. The files have no charset tag. The door preserves caller bytes,
uses 236-byte users and 664-byte little-endian questions, and rechecks
the vote flag under lock. The `VoteUsers` and `VoteQuestions` updates
are separate. A failed question update attempts to undo the flag. A
crash or failed rollback can leave mismatched files. Stop all nodes,
inspect any leftover `.new` file and reconcile or restore both files
from a consistent backup before restarting. Replacement checks writes
and close but provides no power-loss durability guarantee.

Ski shares `ski-rust.tsv` and `ski-rust.syn` under `SkiScores`. It saves
up to 15 UTF-8 entries under a `SKI1` header, with decimal score and
name separated by a tab. Keep the ABI-dependent C Ski file separate.
