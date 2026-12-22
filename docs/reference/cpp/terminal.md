# C++20 display and input

[C++20 guide](../../guides/cpp.md) · [Session and errors](index.md) · [Binary I/O and services](services.md)

These are `opendoors::door` methods unless indicated. Commands return
`void` and report failures through [exceptions](index.md#errors).

## Text and files

| Call | Input |
| --- | --- |
| `print(text)`, `println(text = {})` | Literal UTF-8 `std::string_view`. |
| `print(fmt, args...)`, `println(fmt, args...)` | `std::format_string` and at least one formatting argument when `__cpp_lib_format >= 202106L`. |
| `write_encoded(bytes, to = destination::both)` | Counted CP437 `std::string_view` including NUL. Also accepts `destination::remote`. |
| `write_emulated(bytes, to = destination::both)` | Trusted NUL-free emulation stream. Also accepts `destination::local`. |
| `send_file(path)` | Native path as `std::string_view`. Omit the extension for automatic selection. |

`print` and `println` borrow UTF-8 text for the call. A single argument
is literal, including braces, backticks and percent signs. Newline bytes
are preserved. Each `println` appends CR LF. With checked standard-library
formatting, `door.println("Hello, {}!", user.name)` is also available.
V6 screen cells are CP437. The binding converts before display and the
native library converts once for UTF-8 terminals. Strict mode rejects
invalid or unrepresentable text before any output. Choose
`.errors(opendoors::encoding_errors::replace)` on the builder for lossy
display. Use `to_utf8` and `from_utf8` for counted file data.

The free functions `to_utf8(bytes, source, policy)` and
`from_utf8(text, target, policy)` take a string view, an `encoding` and
an optional `encoding_errors` policy (default `strict`). Both return
`std::string`. Successful display calls cannot confirm remote delivery.

## Screen

Check `terminal().ansi` before drawing. Rows and columns start at zero.
A `rect{left, top, right, bottom}` includes all four edges.

| Call | Effect or result |
| --- | --- |
| `set_color(foreground, background)` | Two `color` values from `black` through `white`. |
| `set_attribute(unsigned char)` | Set the attribute byte directly. |
| `clear_screen()`, `clear_line()` | Clear and home, or erase to the end of the line. |
| `set_cursor(int row, int column)`, `cursor()` | Move or read a `position{row, column}`. |
| `cell(row, column)` | Return a `screen_cell` with `char32_t character` and `unsigned char attribute`. |
| `draw_box(rect)`, `scroll(rect, int distance)` | Boxes fit within 80 by 25. Positive distance scrolls up, negative down. |
| `save_screen()`, `restore_screen(const screen_snapshot&)` | Capture a `screen_snapshot` or restore it on the same door at unchanged dimensions. |

## Keyboard

| Call | Result |
| --- | --- |
| `read_key()` | Blocking `key`, either `char32_t` or `extended_key` (e.g. `up`, `del`, `f1` through `f12`). |
| `read_event()` | Blocking `event` with `key value` and `origin source` (`local` or `remote`). |
| `read_event_for(duration)`, `poll_event()` | `std::optional<event>` after a bounded wait or one poll. |
| `key_pending()`, `clear_input()` | Boolean hint, or discard type-ahead and partial input. |
| `read_line(std::size_t capacity)` | Edited, echoed `std::string` in UTF-8. Capacity is 1–65534 bytes in the terminal encoding. |
| `answer(choices)` | Wait without echo for a printable ASCII choice from a string view. Return the matching `char` as spelled in `choices`. |

`opendoors::duration` is `std::chrono::duration<long double, std::milli>`.
Finite waits round up to milliseconds through 4294967294. An empty
optional means no complete event. NUL is a character. Negative, nonfinite
and oversized waits fail. A poll can still spend time recognizing an
escape sequence. A partial remote UTF-8 character survives a timeout or
local key.

`read_line(30)` edits up to 30 terminal bytes and returns UTF-8.
CR, LF and a CR LF pair each end one line. Raw reads preserve a following LF.
`answer("YN")` accepts either case. Use `poll()` in long calculations
and `sleep(50ms)` for cooperative delays. Use a steady clock and keep
one deadline through all keys in a frame, as in Ski. There is no
background kernel thread.
