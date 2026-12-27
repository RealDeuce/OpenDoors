# Common tasks across languages

The links below describe the synchronous APIs. C uses one configurable reader
for lines, single characters and answers. The other languages give each use
its own spelling. Use the [caller harness](../reference/python/testing.md)
for an executable in any of these languages.

| Task | C | C++ | Go | Rust | Python |
| --- | --- | --- | --- | --- | --- |
| Active source account | [od_get_launch_info](../reference/api/od_get_launch_info.md) | [launch_info](../reference/cpp/door-launch_info.md) | [LaunchInfo](../reference/go/Door-LaunchInfo.md) | [launch_info](../reference/rust/Door-launch_info.md) | [launch_info](../reference/python/Door-launch_info.md) |
| Declared transport | [od_get_dropfile_transport](../reference/api/od_get_dropfile_transport.md) | [transport](../reference/cpp/drop_record.md) | [Transport](../reference/go/DropRecord-Transport.md) | [transport](../reference/rust/DropRecord-transport.md) | [transport](../reference/python/types.md#droprecord) |
| Sampled budget | [od_get_time_budget](../reference/api/od_get_time_budget.md) | [time_budget](../reference/cpp/door-time_budget.md) | [TimeBudget](../reference/go/Door-TimeBudget.md) | [time_budget](../reference/rust/Door-time_budget.md) | [time_budget](../reference/python/Door-time_budget.md) |
| Door allowance | [od_set_door_time_limit](../reference/api/od_set_door_time_limit.md) | [set_door_time_limit](../reference/cpp/door-set_door_time_limit.md) | [SetDoorTimeLimit](../reference/go/Door-SetDoorTimeLimit.md) | [set_door_time_limit](../reference/rust/Door-set_door_time_limit.md) | [set_door_time_limit](../reference/python/Door-set_door_time_limit.md) |
| Line of text | [od_read_prompt](../reference/api/od_read_prompt.md) | [read_line_with](../reference/cpp/door-read_line_with.md) | [ReadLineWith](../reference/go/Door-ReadLineWith.md) | [read_line_with](../reference/rust/Door-read_line_with.md) | [read_line_with](../reference/python/Door-read_line_with.md) |
| CP437 line | [od_read_prompt](../reference/api/od_read_prompt.md) | [read_cp437](../reference/cpp/door-read_cp437.md) | [ReadCP437](../reference/go/Door-ReadCP437.md) | [read_cp437](../reference/rust/Door-read_cp437.md) | [read_cp437](../reference/python/Door-read_cp437.md) |
| Filtered key | [od_read_prompt](../reference/api/od_read_prompt.md) | [read_char](../reference/cpp/door-read_char.md) | [ReadChar](../reference/go/Door-ReadChar.md) | [read_char](../reference/rust/Door-read_char.md) | [read_char](../reference/python/Door-read_char.md) |
| Menu default | [od_read_prompt](../reference/api/od_read_prompt.md) | [answer_with](../reference/cpp/door-answer_with.md) | [AnswerWith](../reference/go/Door-AnswerWith.md) | [answer_with](../reference/rust/Door-answer_with.md) | [answer](../reference/python/Door-answer.md) |
| Bounded integer | [od_read_integer](../reference/api/od_read_integer.md) | [read_int](../reference/cpp/door-read_int.md) | [ReadInt](../reference/go/Door-ReadInt.md) | [read_int](../reference/rust/Door-read_int.md) | [read_int](../reference/python/Door-read_int.md) |
| Independent lock | [od_lock_file](../reference/api/od_lock_file.md) | [file_lock](../reference/cpp/file_lock.md) | [LockFile](../reference/go/LockFile.md) | [acquire](../reference/rust/FileLock-acquire.md) | [FileLock](../reference/python/types.md#filelock) |
| Inspect a caller | [od_inspect_dropfile](../reference/api/od_inspect_dropfile.md) | [drop_record](../reference/cpp/drop_record.md) | [DetectDropFile](../reference/go/DetectDropFile.md) | [detect](../reference/rust/DropRecord-detect.md) | [DropRecord](../reference/python/types.md#droprecord) |
| Literal color | [od_write_literal](../reference/api/od_write_literal.md) | [print_literal](../reference/cpp/door-print_literal.md) | [PrintLiteral](../reference/go/Door-PrintLiteral.md) | [print_literal](../reference/rust/Door-print_literal.md) | [print](../reference/python/Door-print.md) |
| Fit text | [CP437](../reference/api/od_fit_text.md) or [UTF-8](../reference/api/od_fit_utf8.md) | [fit_text](../reference/cpp/fit_text.md) | [FitText](../reference/go/FitText.md) | [fit_text](../reference/rust/Terminal-fit_text.md) | [fit_text](../reference/python/types.md#fit_text) |
| Color support | [od_supports_color](../reference/api/od_supports_color.md) | [supports_color](../reference/cpp/door-supports_color.md) | [SupportsColor](../reference/go/Door-SupportsColor.md) | [supports_color](../reference/rust/Door-supports_color.md) | [supports_color](../reference/python/Door-supports_color.md) |
| Optional cursor placement | [od_try_set_cursor](../reference/api/od_try_set_cursor.md) | [try_set_cursor](../reference/cpp/door-try_set_cursor.md) | [TrySetCursor](../reference/go/Door-TrySetCursor.md) | [try_set_cursor](../reference/rust/Door-try_set_cursor.md) | [try_set_cursor](../reference/python/Door-try_set_cursor.md) |
| Cursor support | [od_supports_cursor](../reference/api/od_supports_cursor.md) | [supports_cursor](../reference/cpp/door-supports_cursor.md) | [SupportsCursor](../reference/go/Door-SupportsCursor.md) | [supports_cursor](../reference/rust/Door-supports_cursor.md) | [supports_cursor](../reference/python/Door-supports_cursor.md) |
| Geometry | [od_get_geometry](../reference/api/od_get_geometry.md) | [geometry](../reference/cpp/door-geometry.md) | [Geometry](../reference/go/Door-Geometry.md) | [geometry](../reference/rust/Door-geometry.md) | [geometry](../reference/python/Door-geometry.md) |
| Frame input | [od_poll_input](../reference/api/od_poll_input.md) | [poll_input](../reference/cpp/door-poll_input.md) | [PollInput](../reference/go/Door-PollInput.md) | [poll_input](../reference/rust/Door-poll_input.md) | [poll_input](../reference/python/Door-poll_input.md) |
| Page text | [od_page_chunk](../reference/api/od_page_chunk.md) | [page_chunk](../reference/cpp/door-page_chunk.md) | [PageChunk](../reference/go/Door-PageChunk.md) | [page_chunk](../reference/rust/Door-page_chunk.md) | [page_chunk](../reference/python/Door-page_chunk.md) |
| Pause | [od_pause](../reference/api/od_pause.md) | [pause](../reference/cpp/door-pause.md) | [Pause](../reference/go/Door-Pause.md) | [pause](../reference/rust/Door-pause.md) | [pause](../reference/python/Door-pause.md) |
| Choose a record | [od_select](../reference/api/od_select.md) | [select](../reference/cpp/door-select.md) | [Select](../reference/go/Door-Select.md) | [select](../reference/rust/Door-select.md) | [select](../reference/python/Door-select.md) |
| Probe a handle | [od_is_stream_socket](../reference/api/od_is_stream_socket.md) | [is_stream_socket](../reference/cpp/is_stream_socket.md) | [IsStreamSocket](../reference/go/IsStreamSocket.md) | [is_stream_socket](../reference/rust/DoorBuilder-is_stream_socket.md) | [is_stream_socket](../reference/python/types.md#is_stream_socket) |
| Operator hours | [od_can_page](../reference/api/od_can_page.md) | [can_page](../reference/cpp/door-can_page.md) | [CanPage](../reference/go/Door-CanPage.md) | [can_page](../reference/rust/Door-can_page.md) | [can_page](../reference/python/Door-can_page.md) |

## Choose a caller and save key

Inspect the launch record before opening a session if your door requires a
particular transport, baud rate or account format. For example, to prefer
a BBSDEV caller to a DOOR32 caller in C++, use ordered discovery.

```cpp
using namespace opendoors;
auto caller = drop_record::find(directory, {drop_format::bbsdev, drop_format::door32});
auto original = caller.source();
```

Only a missing format advances the search. Catch
[drop_error](../reference/cpp/drop_record.md) to handle ambiguity, malformed
records and I/O errors. Check `original.baud` and `original.local_display`
before passing the record to [run_from](../reference/cpp/door_builder-run_from.md).
Use [launch overrides](launcher-options.md) to change session settings.

For new saves, choose a namespace for each host and account scheme. Use
the launch snapshot to distinguish a supplied key from a number fallback.
Decide explicitly how to handle callers with neither. For existing saves,
check how the door derives its keys before changing that policy.

Legacy decimal fields in GAP, Wildcat, CHAIN, TriBBS and SFDOORS retain
up to 254 digits. The historical account field takes the low 16 bits
even when the number exceeds the host's signed integer range. This can
**change a legacy save key** that depended on overflow. For example,
an old projection of 65535 can become 42. Check existing records and
resolve collisions explicitly before migrating. Leading zeros remain
part of the source number. DOOR32 retains its published range of
0 through 2147483647 and uses minutes, including when a producer may have
used a placeholder account or a different time unit.

[Wildcat companions](launcher-options.md#wildcat-companion-files) can
change the active name, alias and graphics settings. If existing saves
depend on the primary DOOR.SYS alone, disable companion discovery before
startup. Check the [writeback result](../reference/api/od_get_writeback_info.md)
separately from the exit reason. A disconnect and a failed update can
occur in the same session.

## Set a session deadline

If an allowance starts at session initialization, pass the original
duration to [SetDoorDeadline](../reference/go/Door-SetDoorDeadline.md).
This Go example requests a five-minute warning only for longer allowances.
If three seconds have already passed on a 301-second allowance, the next
kernel pass issues the warning immediately.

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

Use [TimeBudget](../reference/go/Door-TimeBudget.md) to decide
whether another round will fit. [ClearDoorDeadline](../reference/go/Door-ClearDoorDeadline.md)
removes the runtime limit. Check `Source` before interpreting a zero duration.
The remaining time rounds up to whole seconds. Compare it with the
[matching timestamp](../reference/go/Door-TimeBudget.md#example) for display
and keep the original deadline for enforcement.

A read deadline limits one prompt. A door allowance also applies during
blocking calls such as `PageSysop`. Use `SetTimeRemaining` only for
actual changes to the BBS balance. With 45 minutes on file and a 20-minute
door limit, five minutes of play leaves 40 minutes on the BBS.

## Style prompts and validate answers

Use temporary colors for literal text, including names supplied by a
caller. The following Python example batches adjacent color changes
and restores the input color after an invalid price.

```python
from opendoors import Color, fit_text

label = fit_text(door.user.display_name, 18, replacement="?") or "Player"
door.print_batch([("Player ", Color.GREEN), (label, Color.YELLOW)])
door.println()
choice = door.answer("PHTQ", default="P", echo=True, newline=True)
price = door.read_int(5, 20, default=11, invalid="Choose 5 to 20. ", invalid_fg=Color.YELLOW)
door.pause("Already installed. Press any key.", fg=Color.YELLOW)
```

Integer input checks the entire response. Catch `InvalidInput` to handle
invalid answers yourself. For a [paginated selection](../reference/python/Door-select_page.md),
check for `None` first. If `result.selected` is true, `result.index`
identifies the chosen record. Otherwise fetch the requested page.

## Service a contended save

Pass a closure to the retry loop in the save layer. It borrows the active
Rust door on its opening thread between attempts. The example takes a
nonblocking attempt returning a guard on success and uses Escape to cancel.

```rust
use opendoors::{Destination, Door, Result};
use std::time::Duration;

fn retry<T>(
    mut attempt: impl FnMut() -> Result<Option<T>>,
    mut service: impl FnMut() -> Result<bool>,
) -> Result<Option<T>> {
    loop {
        if let Some(guard) = attempt()? {
            return Ok(Some(guard));
        }
        if !service()? {
            return Ok(None);
        }
    }
}

fn acquire<T>(door: &mut Door, attempt: impl FnMut() -> Result<Option<T>>)
    -> Result<Option<T>>
{
    let mut first = true;
    retry(attempt, || {
        door.poll()?;
        if first {
            door.write_encoded(b"Waiting for file...", Destination::Both)?;
            first = false;
        }
        door.sleep(Duration::from_millis(25))?;
        Ok(door.poll_key_byte()? != Some(27))
    })
}
```

Adapt the error type to propagate file errors. This example consumes
other keys. Pass them to the game's dispatcher if they matter, or omit
the key read entirely. Propagate session termination and use the saved
exit snapshot for cleanup. Never run this closure in an OpenDoors callback.

## Handle local navigation and resizing

If a local game needs the arrow keys, release the operator time shortcuts
only when they still have their default bindings.

```cpp
using namespace opendoors;
if (d.connection() == connection::local) {
    if (d.get(fields::key_moretime) == (OD_KEY_UP << 8))
        d.set(fields::key_moretime, 0);
    if (d.get(fields::key_lesstime) == (OD_KEY_DOWN << 8))
        d.set(fields::key_lesstime, 0);
}
```

Check `d.geometry().fits(80, 24)` for a full-screen layout. A shorter
paging length can still be appropriate for scrolling text. Measure the
[physical console](../reference/cpp/door-physical_size.md) when centering
a [retained frame](terminal-services.md). If the window shrinks and
[try_set_cursor](../reference/cpp/door-try_set_cursor.md) returns false,
recenter on the next frame.
