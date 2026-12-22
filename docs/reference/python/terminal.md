# Python display and input

[Python guide](../../guides/python.md) · [Session and errors](index.md) · [Binary I/O and services](services.md)

These methods belong to `Door`. Commands without a listed result return
`None` and report failures through [exceptions](index.md#ownership-and-errors).

## Text and files

| Call | Effect |
| --- | --- |
| `print(text)`, `println(text="")` | Display a literal `str`. Format with f-strings. `println` appends CR LF. Control characters keep their terminal effects. |
| `write_encoded(data, to=Destination.BOTH)` | Display counted CP437 `bytes`, including NUL. Also accepts `Destination.REMOTE`. |
| `write_emulated(data, to=Destination.BOTH)` | Interpret a trusted stream of `bytes` without NUL. Also accepts `Destination.LOCAL`. |
| `send_file(path)` | Display a file. Omit the extension for native format selection. |

BBSDEV caller names use UTF-8 even on CP437 terminals. The display still
uses CP437 cells. An explicit BBSDEV encoding overrides the default.
Strict output rejects unavailable characters before writing. With
`errors="replace"` outgoing substitutions use question marks and malformed
UTF-8 input uses U+FFFD. Let the library perform wire conversion once.

## Screen

Check `door.terminal.ansi` before drawing. Rows and columns start at zero.
`Rect(left, top, right, bottom)` includes all four edges.

| Member | Effect or result |
| --- | --- |
| `cursor`, `set_cursor(row, column)` | Read the `(row, column)` tuple property or move the cursor. |
| `cell(row, column)` | Return `Cell(character, attribute)` without moving the cursor. |
| `set_color(foreground, background)`, `set_attribute(attribute)` | Supply two `Color` values (`BLACK` through `WHITE`) or one attribute byte (0–255). |
| `clear_screen()`, `clear_line()` | Clear and home, or erase to the end of the line. |
| `draw_box(rect)`, `scroll(rect, distance)` | Boxes fit within 80 by 25. Positive distance scrolls up, negative down. |
| `save_screen()`, `restore_screen(screen)` | Capture a `SavedScreen` or restore it on the same session at unchanged dimensions. |

## Keyboard

| Call | Result |
| --- | --- |
| `read_key(timeout=None)` | `Key(kind, char, number)` or `None` on timeout. |
| `read_event(timeout=None)` | `InputEvent(source, key)` with `InputSource.LOCAL` or `InputSource.REMOTE`, or `None` on timeout. |
| `key_pending()`, `clear_input()` | Boolean hint, or discard queued and partially decoded input. |
| `read_line(max_bytes)` | Edited, echoed `str` with a limit of 1–65534 bytes in the connection encoding. |
| `answer(choices)` | Match printable ASCII without echo, ignoring case. Return one character as spelled in `choices`. |

`KeyKind.CHAR` supplies `char`. `KeyKind.FUNCTION` and `KeyKind.EXTENDED`
supply `number`. Navigation keys have their own kinds such as `KeyKind.UP`.
Use a `timedelta` for a finite timeout. `read_key` and `read_event` wait
indefinitely when the timeout is omitted or `None`. Only a finite timeout can return `None`.
A zero duration polls once. Positive durations round up to milliseconds
through 4294967294. V6 may wait up to 250 ms between escape
bytes on a zero poll. Use a positive remaining budget for each game frame.

A partial character can make `key_pending()` true. Complete it before
raw reads, native menus or paging. `clear_input()` discards pending bytes.
CR, LF and CRLF each end one line. A CR returns immediately. The next
decoded read skips a paired LF from the same source. Raw reads still
receive every byte.

Native menus and `page_sysop()` can delay Python signal handling, as can
emulated display pauses and reservation acquisition. Ordinary event waits,
sleep and raw transfers return to Python between bounded waits.
