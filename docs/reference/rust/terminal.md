# Rust display and input

[Rust guide](../../guides/rust.md) · [Session and errors](index.md) · [Binary I/O and services](services.md) · [Raw C bindings](sys.md)

These `Door` methods take `&mut self` and return `Result<()>` unless
another result is shown. See [errors](index.md#errors) for failure cases.

## Text and files

| Call | Behavior |
| --- | --- |
| [`print(text: impl Display)`](Door-print.md), [`println(text: impl Display)`](Door-println.md) | Format literal text for both screens. `println` adds CR LF. |
| [`write_encoded(bytes: &[u8], to: Destination)`](Door-write_encoded.md) | Counted CP437 including NUL. Use `Both` or `Remote`. |
| [`write_emulated(bytes: &[u8], to: Destination)`](Door-write_emulated.md) | Trusted ANSI, AVATAR or BBS codes without NUL. Use `Both` or `Local`. Local output leaves a remote virtual screen alone. |
| [`send_file(path: impl AsRef<Path>)`](Door-send_file.md) | Omit the extension for RIP, AVATAR, ANSI or plain file selection. |

`print` accepts any Rust display value, including `format_args!`.
Percent signs and backticks are literal. The display
model uses CP437 cells. Strict mode rejects an unrepresentable string before
display. Replacement mode emits `?` for unavailable glyphs and U+FFFD for
malformed UTF-8 input. V6 converts outgoing CP437 to UTF-8 once when enabled.
The launcher can override the requested encoding. Control characters retain
their terminal effects. Use trusted display files and emulation streams.

Display success cannot confirm remote delivery. For strict file
conversion, [`Encoding::encode(self, text: &str)`](Encoding-encode.md) returns `Result<Vec<u8>>`
and [`Encoding::decode(self, bytes: &[u8])`](Encoding-decode.md) returns `Result<String>`.

## Screen

| Call | Effect or result |
| --- | --- |
| [`set_color(foreground: Color, background: Color)`](Door-set_color.md), [`set_attribute(attribute: u8)`](Door-set_attribute.md) | Choose colors from `Black` through `White` or set the attribute byte. |
| [`cursor() -> Result<(u16, u16)>`](Door-cursor.md), [`set_cursor(row: u16, column: u16)`](Door-set_cursor.md) | Read or move the cursor. |
| [`cell(row: u16, column: u16) -> Result<Cell>`](Door-cell.md) | Read `character: char` and `attribute: u8`. |
| [`clear_screen()`](Door-clear_screen.md), [`clear_line()`](Door-clear_line.md) | Clear and home, or erase to the end of the line. |
| [`draw_box(rect: Rect)`](Door-draw_box.md), [`scroll(rect: Rect, distance: i16)`](Door-scroll.md) | Draw a border or scroll up by a positive distance, down by a negative one. |
| [`save_screen() -> Result<SavedScreen>`](Door-save_screen.md), [`restore_screen(screen: &SavedScreen)`](Door-restore_screen.md) | Capture a snapshot or restore it. |

Use [`Rect::new(left, top, right, bottom)`](Rect-new.md) with inclusive `u16` edges.
Cursor methods take zero-based row and column. The active window may be smaller
than the BBS-reported dimensions. V6 boxes must fit within 80 by 25.
Snapshots are opaque and valid only in the session and dimensions that
created them. Check terminal capabilities before drawing. Ski includes
a plain-text path.

## Keyboard

| Call | Result |
| --- | --- |
| [`read_key()`](Door-read_key.md), [`read_event()`](Door-read_event.md) | Block for `Result<Key>` or `Result<InputEvent>`. |
| [`read_event_timeout(timeout: Duration)`](Door-read_event_timeout.md), [`poll_event()`](Door-poll_event.md) | `Result<Option<InputEvent>>` after a bounded wait or one poll. |
| [`key_pending()`](Door-key_pending.md), [`clear_input()`](Door-clear_input.md) | `Result<bool>` indicating pending input, or `Result<()>` after discarding it. |
| [`read_line(capacity: usize)`](Door-read_line.md) | `Result<String>` containing edited text. |
| [`answer(choices: &str)`](Door-answer.md) | `Result<char>` for a case-insensitive printable ASCII choice without echo. |

`InputEvent` carries `source` (`InputSource::Local` or `Remote`) and `key`.
Match `Key::Char(char)`, navigation variants such as `Key::Up`,
`Key::Function(u8)` or `Key::Extended(u8)` for an unknown scan code.

`read_event` returns both a key and its source. `read_key` discards the
source. V6 translates terminal sequences and remote NUL-prefixed scan
codes while preserving ordinary control keys. Local keyboard bytes use
CP437. Remote UTF-8 prefixes survive timeouts and local keyboard events.
Raw reads, native menus and paging reject a partial character. `clear_input` drops type-ahead and the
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
