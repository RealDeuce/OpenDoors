# Trying the 6.5.0 changes

Build the library and bindings from the same checkout. These additions are
under **Unreleased**. The version files still say 6.4.0. An older installed
library lacks the new entry points.

## Where to start

The links below describe the synchronous APIs. C uses one configurable reader
for lines, single characters and answers. The other languages give each use
its own spelling. Use the [caller harness](../reference/python/testing.md)
for an executable in any of these languages.

| Task | C | C++ | Go | Rust | Python |
| --- | --- | --- | --- | --- | --- |
| Door allowance | [od_set_door_time_limit](../reference/api/od_set_door_time_limit.md) | [set_door_time_limit](../reference/cpp/door-set_door_time_limit.md) | [SetDoorTimeLimit](../reference/go/Door-SetDoorTimeLimit.md) | [set_door_time_limit](../reference/rust/Door-set_door_time_limit.md) | [set_door_time_limit](../reference/python/Door-set_door_time_limit.md) |
| Line of text | [od_read_prompt](../reference/api/od_read_prompt.md) | [read_line_with](../reference/cpp/door-read_line_with.md) | [ReadLineWith](../reference/go/Door-ReadLineWith.md) | [read_line_with](../reference/rust/Door-read_line_with.md) | [read_line_with](../reference/python/Door-read_line_with.md) |
| CP437 line | [od_read_prompt](../reference/api/od_read_prompt.md) | [read_cp437](../reference/cpp/door-read_cp437.md) | [ReadCP437](../reference/go/Door-ReadCP437.md) | [read_cp437](../reference/rust/Door-read_cp437.md) | [read_cp437](../reference/python/Door-read_cp437.md) |
| Filtered key | [od_read_prompt](../reference/api/od_read_prompt.md) | [read_char](../reference/cpp/door-read_char.md) | [ReadChar](../reference/go/Door-ReadChar.md) | [read_char](../reference/rust/Door-read_char.md) | [read_char](../reference/python/Door-read_char.md) |
| Menu default | [od_read_prompt](../reference/api/od_read_prompt.md) | [answer_with](../reference/cpp/door-answer_with.md) | [AnswerWith](../reference/go/Door-AnswerWith.md) | [answer_with](../reference/rust/Door-answer_with.md) | [answer](../reference/python/Door-answer.md) |
| Bounded integer | [od_read_integer](../reference/api/od_read_integer.md) | [read_int](../reference/cpp/door-read_int.md) | [ReadInt](../reference/go/Door-ReadInt.md) | [read_int](../reference/rust/Door-read_int.md) | [read_int](../reference/python/Door-read_int.md) |
| Independent lock | [od_lock_file](../reference/api/od_lock_file.md) | [file_lock](../reference/cpp/file_lock.md) | [LockFile](../reference/go/LockFile.md) | [acquire](../reference/rust/FileLock-acquire.md) | [FileLock](../reference/python/types.md#filelock) |
| Inspect a caller | [od_inspect_dropfile](../reference/api/od_inspect_dropfile.md) | [drop_record](../reference/cpp/drop_record.md) | [InspectDropFile](../reference/go/InspectDropFile.md) | [inspect](../reference/rust/DropRecord-inspect.md) | [DropRecord](../reference/python/types.md#droprecord) |
| Literal color | [od_write_literal](../reference/api/od_write_literal.md) | [print_literal](../reference/cpp/door-print_literal.md) | [PrintLiteral](../reference/go/Door-PrintLiteral.md) | [print_literal](../reference/rust/Door-print_literal.md) | [print](../reference/python/Door-print.md) |
| Fit text | [od_fit_text](../reference/api/od_fit_text.md) | [fit_text](../reference/cpp/fit_text.md) | [FitText](../reference/go/FitText.md) | [fit_text](../reference/rust/Terminal-fit_text.md) | [fit_text](../reference/python/types.md#fit_text) |
| Color support | [od_supports_color](../reference/api/od_supports_color.md) | [supports_color](../reference/cpp/door-supports_color.md) | [SupportsColor](../reference/go/Door-SupportsColor.md) | [supports_color](../reference/rust/Door-supports_color.md) | [supports_color](../reference/python/Door-supports_color.md) |
| Cursor support | [od_supports_cursor](../reference/api/od_supports_cursor.md) | [supports_cursor](../reference/cpp/door-supports_cursor.md) | [SupportsCursor](../reference/go/Door-SupportsCursor.md) | [supports_cursor](../reference/rust/Door-supports_cursor.md) | [supports_cursor](../reference/python/Door-supports_cursor.md) |
| Geometry | [od_get_geometry](../reference/api/od_get_geometry.md) | [geometry](../reference/cpp/door-geometry.md) | [Geometry](../reference/go/Door-Geometry.md) | [geometry](../reference/rust/Door-geometry.md) | [geometry](../reference/python/Door-geometry.md) |
| Frame input | [od_poll_input](../reference/api/od_poll_input.md) | [poll_input](../reference/cpp/door-poll_input.md) | [PollInput](../reference/go/Door-PollInput.md) | [poll_input](../reference/rust/Door-poll_input.md) | [poll_input](../reference/python/Door-poll_input.md) |
| Page text | [od_page_chunk](../reference/api/od_page_chunk.md) | [page_chunk](../reference/cpp/door-page_chunk.md) | [PageChunk](../reference/go/Door-PageChunk.md) | [page_chunk](../reference/rust/Door-page_chunk.md) | [page_chunk](../reference/python/Door-page_chunk.md) |
| Pause | [od_pause](../reference/api/od_pause.md) | [pause](../reference/cpp/door-pause.md) | [Pause](../reference/go/Door-Pause.md) | [pause](../reference/rust/Door-pause.md) | [pause](../reference/python/Door-pause.md) |
| Choose a record | [od_select](../reference/api/od_select.md) | [select](../reference/cpp/door-select.md) | [Select](../reference/go/Door-Select.md) | [select](../reference/rust/Door-select.md) | [select](../reference/python/Door-select.md) |
| Probe a handle | [od_is_stream_socket](../reference/api/od_is_stream_socket.md) | [is_stream_socket](../reference/cpp/is_stream_socket.md) | [IsStreamSocket](../reference/go/IsStreamSocket.md) | [is_stream_socket](../reference/rust/DoorBuilder-is_stream_socket.md) | [is_stream_socket](../reference/python/types.md#is_stream_socket) |
| Operator hours | [od_can_page](../reference/api/od_can_page.md) | [can_page](../reference/cpp/door-can_page.md) | [CanPage](../reference/go/Door-CanPage.md) | [can_page](../reference/rust/Door-can_page.md) | [can_page](../reference/python/Door-can_page.md) |

## Iron Ox

* Replace the private exit-reason lookup and retained control pointer with
  [the saved snapshot](../reference/rust/Door-exit_info.md). Read
  `opendoors::exit_info()` inside the existing hook or after an operation
  reports session end. The snapshot includes the restored minutes and the
  graphics flags in effect at exit.
* Use [set_silent](../reference/rust/Door-set_silent.md) for subsequent local
  output. Try the Unix zero-baud stream and pipe prompts without changing
  native communication fields or flushing all C streams.
* Keep Iron Ox's DOS-compatible byte-range locks. During contention the
  save loop can accept a closure that borrows the door and services it
  between attempts. See the [Rust trial](../development/behavior-audit.md#phase-3-feedback-from-the-rust-port).

## Sherlock

Sherlock's allowance starts at session initialization. Pass the original
allowance directly to [SetDoorDeadline](../reference/go/Door-SetDoorDeadline.md).
After three seconds a 301-second allowance has 298 seconds left. The next
kernel pass warns immediately. Exactly 300 seconds gets no warning in
this example. An exhausted allowance ends play immediately.

```go
warning := time.Duration(0)
if allowance > 5*time.Minute {
    warning = 5*time.Minute
}
notice := "\r\nFive minutes left.\r\n"
done := "\r\nTime is up.\r\n"
if err := d.SetDoorMessages(&notice, &done); err != nil {
    return err
}
return d.SetDoorDeadline(allowance, warning)
```

Use [EffectiveTime](../reference/go/Door-EffectiveTime.md) to decide
whether another round will fit. [ClearDoorDeadline](../reference/go/Door-ClearDoorDeadline.md)
removes the runtime limit.

* Try expiry inside `PageSysop`. Check `LastExitInfo` for `ReasonDoorLimit`.
  After five charged minutes from a 45-minute file with a 20-minute cap,
  expect 40 minutes back. Use `SetTimeRemaining` only for actual balance changes.
* Use `ReadCP437` for fixed-size records and `ReadChar` for a printable key
  or Enter. A read deadline uses the session clock. It limits that one prompt.
  A door allowance continues across prompts and native blocking calls.
* Use `ReadOptions{Discard: true}` for permissive CP437 lines and
  `ReadOptions{Controls: true}` for Backspace or other control responses.
  Warnings can arrive during a read. Keep that read active. The prompt
  preserves the answer, including masked and hidden input. If your
  message moves the cursor, include any needed cursor restoration.
* Start a `Pager` with the header's line count. In the continuation handler
  inspect the key returned by `Pause` to choose abort, advance or nonstop.
  Feed pre-wrapped CP437 files or buffers and call `FinishPage` at EOF. See the [loop](../reference/go/Door-PageChunk.md).
* Test a disconnect during an investigation. Protect the post-session rating
  update with a [dedicated lock file](multinode.md#independent-file-locks).
  All cooperating programs need to use the same locking convention.
  Repeat the [BBSDEV caller trials](../development/behavior-audit.md#scripted-caller-results)
  alongside the separate DOOR32 tests for Telnet negotiation.
* Use `ConfigEx.RegisterFlags` on the application's flag set. Probe an
  untyped numeric endpoint only if the launcher guarantees it is a device
  or a connected stream. The probe cannot tell raw data from Telnet.
  `CanPage` includes the opening minute and excludes the closing minute.

## Potshop

```python
from opendoors import Color, fit_text

label = fit_text(door.user.display_name, 18) or "Local"
door.println(label, fg=Color.YELLOW)
choice = door.answer("PHTQ", default="P", echo=True, newline=True)
price = door.read_int(5, 20, default=11, invalid="Choose 5 to 20. ")
door.pause("Already installed. Press any key.")
```

Test `0200` at the price prompt, then enter a valid price. Try an accented
caller name on a plain terminal. For a paged list, pass the labels to
`select` and use its zero-based result to index the original records.
Check explicitly for `None` on cancellation. Use `door.supports_color`,
`door.supports_cursor` and `door.terminal.fits(78, 22)` for layout decisions.
Use [one argument parser](../reference/python/Door-from_namespace.md) to
show help or run maintenance without opening a session.

## BBSGolf32

Use [drop_record and open_from](launcher-options.md#inspecting-a-caller)
before assigning account identity. Preserve the source format alongside
the original number or opaque ID. Check a DOOR32 account above 65535,
a mixed-case handle and a long UTF-8 BBSDEV name. Keep the format
preference order and permitted connection types in the game.

Compare `geometry().rows` with the separate page length and check the
source of each dimension. Try an arrow split across two animation frames
using `poll_input()`. Arrival is measured when OpenDoors queues the last
byte. A raw remote UTF-8 frame can use [write_raw](../reference/cpp/door-write_raw.md).
It bypasses the virtual screen. See the [shortcut example](../development/behavior-audit.md#bbsgolf32)
for releasing the default time adjustment keys.

The current checkout lacks public APIs for standalone terminal access and
retained rendering. Use Golf's existing implementations as a baseline for
the [two open trials](../development/behavior-audit.md#phase-3-feedback-from-bbsgolf32).
Report the other migration results independently. For the renderer, save
an example frame and a small update. For the editor, record the console
state that must survive cancellation and subsequent game startup.

## Feedback for phase 3

For each workaround, record whether it could be removed and any behavior
that changed. A small caller script, input bytes, terminal profile, drop
format and before-and-after file values make differences reproducible.
Use invented caller IDs and a private copy of the game data.
