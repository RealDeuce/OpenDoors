# Writing a C++ door

Use C++20, exceptions and the hosted SDK built from this revision. The
binding is header-only. Your application still links one OpenDoors C
library. There is no separate C++ library or runtime service to install.
The existing [C interface](programming-tutorial.md) remains available to
older C++ and DOS programs.

For method signatures and return values, see the [C++20 API reference](../reference/cpp/index.md).

## Build Hello

OpenDoors permits one native initialization attempt per process, including
failed initialization. Run each additional session in a new process.
Inspect and validate caller records before opening the door.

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
    door.print("Hello world! This is a very simple OpenDoors program.\n\r");
    door.print("Press any key to return to the BBS!\n\r");
    door.read_key();
    door.finish();
    return 0;
} catch (const opendoors::error& e) {
    if (e.code() == opendoors::errc::help_requested) {
        std::cout << "hello " << opendoors::launcher_usage << "\n";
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
find_package(OpenDoors 6.5 CONFIG REQUIRED COMPONENTS ${variant})
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(CheckCXXSourceCompiles)
include(CMakePushCheckState)
cmake_push_check_state(RESET)
set(CMAKE_REQUIRED_LIBRARIES OpenDoors::${variant})
if(CMAKE_C_COMPILER_LOADED)
    include(CheckCSourceCompiles)
    unset(OPENDOORS_NATIVE_SDK CACHE)
    check_c_source_compiles([=[
        #include <OpenDoor.h>
        #if !defined(OD_API_REVISION) || OD_API_REVISION < 9
        #error Older native SDK
        #endif
        int main(void) { return od_get_time_budget(NULL, NULL, NULL) + od_check_wildcat(NULL, NULL, TRUE, NULL, 0, NULL); }
    ]=] OPENDOORS_NATIVE_SDK)
    if(NOT OPENDOORS_NATIVE_SDK)
        message(FATAL_ERROR "OpenDoors SDK revision 9 or later required")
    endif()
endif()
unset(OPENDOORS_SDK_FEATURES CACHE)
check_cxx_source_compiles([=[
    #include <opendoors.hpp>
    #if !defined(OD_API_REVISION) || OD_API_REVISION < 9
    #error Missing OpenDoors SDK features
    #endif
    static_assert(opendoors::api_revision == OD_API_REVISION);
    static_assert(std::is_member_function_pointer_v<decltype(&opendoors::door::read_char)>);
    static_assert(std::is_member_function_pointer_v<decltype(&opendoors::door::read_line_with)>);
    static_assert(std::is_member_function_pointer_v<decltype(&opendoors::door::read_cp437)>);
    static_assert(std::is_copy_assignable_v<opendoors::drop_record>);
    static_assert(std::is_same_v<decltype(std::declval<opendoors::drop_record>().name()),
                                 std::string>);
    int main() {
        DWORD s;
        tODTransport info;
        auto glyph = opendoors::cp437_to_unicode(0x82);
        auto byte = opendoors::unicode_to_cp437(glyph);
        static_assert(std::is_same_v<decltype(std::declval<opendoors::door&>().time_budget()),
                                     opendoors::time_budget>);
        static_assert(std::is_same_v<decltype(opendoors::door::writeback_info()),
                                     std::optional<opendoors::writeback_info>>);
        od_set_input_pending(FALSE);
        return od_get_dropfile_transport(nullptr, &info) + od_get_time_budget(&s, nullptr, nullptr)
            + od_get_writeback_info(nullptr, nullptr, nullptr)
            + byte.value_or(0)
            + od_check_wildcat(nullptr, nullptr, TRUE, nullptr, 0, nullptr)
            + od_local_stdio_compatible(nullptr, TRUE)
            + od_try_set_cursor(1, 1) + od_get_launch_info(nullptr, nullptr, nullptr, nullptr);
    }
]=] OPENDOORS_SDK_FEATURES)
cmake_pop_check_state()
if(NOT OPENDOORS_SDK_FEATURES)
    message(FATAL_ERROR "Requires matching OpenDoors C++ and C SDK revision 9 or later")
endif()
add_executable(hello hello.cpp)
target_link_libraries(hello PRIVATE OpenDoors::${variant})
```

The [SDK revision](../reference/constants/general.md#od_api_revision)
identifies the available interfaces within a release line.
The C++ headers declare `opendoors::api_revision` independently.
The probe checks the C and C++ revisions, both CP437 scalar helpers, record
assignment, temporary string ownership and the three unambiguous reader
signatures. It links the time budget, writeback and companion queries
without running the program. A link check cannot detect older libraries
with the same symbols or stale inline code in headers such as `detail/input.hpp`.

Install the complete SDK in a clean prefix and reconfigure from a fresh
build directory. Rebuild all C++ consumers. To check the installed input
decoder, send `x` and Escape over a socket and immediately half-close the
sending side. With automatic carrier detection enabled, keep polling until
the session ends. Both keys should arrive exactly once before carrier loss.

The exported library keeps the C99 build requirement private.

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
Clang, MSVC and MinGW-w64. Basic output works without
the optional C++20 formatting library. If a header or transport symbol is
missing, check the cached package directory, include search order and
loaded library. Start with a fresh build directory after switching SDKs.

## Launch and lifetime

The builder copies strings. Portable options take precedence over defaults.
Use `overrides` for explicit application choices. The last local or drop option wins.
Arguments with values use a separate word.

| Option | Effect |
| --- | --- |
| `--local`, `-l` | Ignore drop files and BBSDEV_DRP. |
| `--drop PATH`, `-d PATH` | Select a file or directory ahead of environment discovery. |
| `--silent` | Suppress the name prompt and request silent presentation. |
| `--node N`, `-n N` | Use node 0 through 65535 for discovery and play. Zero requests local mode. Remote connections use node 1 in its place. |
| `--time N`, `-t N` | Cap the session at 1 to 1440 minutes. Zero removes the cap. |
| `--telnet-binary MODE` | Set the fallback to `none`, `rx`, `tx` or `both`, from the door's perspective. |
| `--help`, `-h` | Raise `errc::help_requested` so the application controls usage and exit status. |

See the [additional launcher options](launcher-options.md)
for caller overrides, [terminal dimensions](launcher-options.md#terminal-dimensions),
[graphics modes](launcher-options.md#graphics-modes), UTF-8 and inherited connections.
For example, `--drop door32.sys --socket 7` uses the inherited raw socket
and still loads the caller from the file.

Use `--drop BBSDEV.DRP` or `--drop DOORDROP.INI` to
[select a caller file](launcher-options.md#selecting-a-caller-file) by name.
For other filenames, set `BBSDEV_DRP` or
`DOORDROP_INI` to the absolute path. Identity fields use UTF-8 even on
CP437 connections.

Only use trusted launcher records and inherited descriptors. Program name
and version each fit 39 CP437 bytes. Log paths fit 79 bytes. Use native path bytes on Unix and ASCII paths on Windows.
Embedded NULs in these settings are invalid.

Use one session per process, owned by a single application module. Pass
the noncopyable, nonmovable door by `opendoors::door&` and keep all guards
within its lifetime. All C++ names are under `opendoors`.
The umbrella header also includes [OpenDoor.h](../reference/api/index.md),
so the original global C declarations and compatibility macros remain
visible. Leave the lifecycle, hooks and control structure to the binding.
Independent plugins or another binding cannot coordinate initialization
through the C++ inline state.

Call `finish()` to return to the BBS and report shutdown errors. Use
`hangup()` only to request disconnection. For checked cleanup when your
application throws, pass a callable to [`door_builder::run`](../reference/cpp/index.md#opening-and-closing).

### Sharing a session between threads

Any application thread can use or destroy the door once the previous thread
has finished with it. **The application must serialize access.** Hand off
with `std::thread::join()` or use a shared mutex. Hold the lock for each
complete operation, including blocking reads, notification drains, guard
cleanup and shutdown. Stop all users before destroying the door. Apply the
same rule to native helpers such as
[`split_command_line()`](../reference/cpp/split_command_line.md) and
Windows console functions. Avoid reentering the door from callbacks. The
[Windows frame callbacks](../reference/cpp/door_builder-callbacks.md)
may only signal work to the application.

On Unix, threaded applications should manage `SIGHUP` themselves. Include
`feature::sighup` in the builder's disabled features before opening the door.
Otherwise shutdown can undo the startup signal mask change on the wrong
thread. A signal handler or listener thread can call
[`door::notify_hangup()`](../reference/cpp/door-notify_hangup.md) without
taking the application lock, even during a blocking read.

For example, after arranging signal delivery on Unix, a worker can read a
line while the main thread handles unrelated work. Include `<future>`.
Calling `get()` waits for the read to finish and propagates any exception.
The main thread can then use the door again.

```cpp
using namespace opendoors;
auto builder = door::builder();
#ifdef ODPLAT_NIX
builder.set(fields::disable, disabled_features{feature::sighup});
#endif
auto d = builder.open();
auto reader = std::async(std::launch::async, [&] { return d.read_line(80); });
// Do work here that does not access OpenDoors.
auto line = reader.get();
d.finish();
```

## Caller and clock

Read `door.user()` for an owned snapshot. Use `door.time_remaining()`
when you need the current balance. The [caller and clock reference](../reference/cpp/index.md#caller-and-clock)
explains how to handle a saturated clock.

## Display and input

Build the [C++ examples](https://github.com/RealDeuce/OpenDoors/tree/master/cpp)
with the same installed SDK as Hello. Run Ski and Vote from a writable
directory for their data files.

### Grand Slalom

Run `ski --local --silent`. Press **Enter** to start, **Q** to ski left
and **W** to ski right. The arrow keys and **A**/**D** also work. Each
beep signals a narrower course. After a crash, press **Enter** to return
to the menu. **H** shows the top 15 scores with local dates. **E** returns
to the BBS with exit status 10, just like the C game.

In [ski.cpp](https://github.com/RealDeuce/OpenDoors/blob/master/cpp/examples/ski.cpp),
`race` sets a deadline before drawing each frame. Every call to
[`read_event_until`](../reference/cpp/door-read_event_until.md) uses that
same deadline so steering cannot extend the 100 ms frame. Plain terminals
show an ASCII course. ANSI and AVATAR show block graphics, and ANSI
cursor movement leaves tracks behind the skier.

The [shared scoreboard](examples.md#ski) uses `SKI2`. Keep older `SKI1`
files and the native game's `skigame.dat` separate.

### Vote

Run `vote --local --silent`. Press **A** to add a question and up to 15
answers. End the list with a blank line, decide whether voters may add
answers and confirm the save. Use **V** to vote and **R** to see results.
Choose a question with **1–9** or **A–H**. **N** and **P** change pages
and **Q** leaves the list. Type an answer number and press **Enter**.

By default, results include only questions you have answered. Add
`ViewUnanswered Yes` to `door.cfg` to include every question. See the
configuration callback in [vote.cpp](https://github.com/RealDeuce/OpenDoors/blob/master/cpp/examples/vote.cpp).
Vote tries a [menu file](../reference/cpp/door-menu.md) named `VOTE`
before drawing its built-in menu. At the main menu, **P** pages the
operator, **E** returns to the BBS and **H** asks you to confirm hangup.

### Windows and editors

For [windows, editors and local graphics](../reference/cpp/capabilities.md),
use the same door. For example, save a panel before drawing over it and
restore the cells afterward.

```cpp
opendoors::rect panel{0, 0, 19, 2};
auto saved = door.read_cells(panel);
door.draw_box(panel);
door.set_cursor(1, 2);
door.print_markup("`bright cyan`Press a key");
door.read_key();
door.write_cells(panel, saved);
```

## Binary transfers

Run Binary with a dedicated [protocol client](examples.md#binary).
Keep the [output guard](../reference/cpp/services.md#raw-transfers)
alive across retries.

## Shared files and notifications

Vote uses a [reservation guard](../reference/cpp/services.md#shared-files)
to protect each file update. Review the [record formats](examples.md#vote)
before sharing data between nodes. If you enable
[notifications](../reference/cpp/services.md#notifications), display the
intercepted time warnings yourself.
