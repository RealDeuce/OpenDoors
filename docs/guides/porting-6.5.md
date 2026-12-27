# Trying the 6.5.0 changes

Build the library and bindings from the same checkout. These additions are
under **Unreleased**. The version files still say 6.4.0. An older installed
library lacks the new entry points.

For the next trial compare SDK revision 9 with `0be045492f12` (SDK 8)
using private builds and disposable caller records.

## Updating from SDK revision 8

* **Remote input.** With automatic carrier detection enabled, keep polling
  until session shutdown. A socket can close while the decoder is waiting
  for the rest of an Escape sequence. An empty poll at that point leaves
  the session active. The kernel can deliver the final key and then record
  carrier loss. Checking the carrier as a loop condition can skip that key.
  If you disable automatic detection, a disconnected read leaves cleanup
  to the application.
* **C++.** The [character](../reference/cpp/door-read_char.md),
  [text line](../reference/cpp/door-read_line_with.md) and
  [CP437 line](../reference/cpp/door-read_cp437.md) readers now use
  default policy arguments. Calls without a policy keep printable or
  strict behavior. A pointer to a member function must use its full
  signature. Rebuild with the [SDK 9 probe](cpp.md#build-hello).
* **Python.** Both navigation and selection are nonempty tuples.
  Replace a truth test on the result of [select_page](../reference/python/Door-select_page.md)
  with an explicit cancellation check followed by `result.selected`.
  An index of zero is a valid choice. A navigation offset is never a
  chosen record.

For the disconnect trial, send `x` followed by Escape and immediately
half-close the sending side. Expect both keys once and a carrier-loss
exit. Repeat without sending a key, including a run with an occupied
accounting staging file. Check the shutdown reason and writeback result
independently. Compare ordinary transcripts and existing saves as well.

## Updating from SDK revision 7

Revision 8 consolidates operations added during 6.5.0 development. Released
6.4.0 callers keep their interfaces. Development callers must rebuild the
native library, headers, binding and application together. Some C symbols
kept their names while their parameter lists changed. Mixing objects can
link successfully and still pass the wrong arguments.

Check [`OD_API_REVISION`](../reference/constants/general.md#od_api_revision)
instead of the four development feature macros. The [installed SDK probe](cpp.md#build-hello)
also checks `opendoors::api_revision` independently and links a call to
[od_get_time_budget](../reference/api/od_get_time_budget.md).

| SDK 7 use | SDK 8 migration |
| --- | --- |
| Simple or detailed inspection | Use [od_inspect_dropfile](../reference/api/od_inspect_dropfile.md) with a mode and optional diagnostics. Replace the C++ path constructor and Rust or Python `inspect` with `detect`. Go uses `DetectDropFile`. Keep `read` for a known format and `find` for ordered discovery. |
| C launch query with or without key provenance | [od_get_launch_info](../reference/api/od_get_launch_info.md) takes a fourth output for key presence. Pass `NULL` to omit it. |
| Integer writeback error | Read the completed writeback diagnostic below and use `code` (Go `Code`). In C the function returns the native code. Pass three null pointers to request only the code. Check availability before interpreting zero. |
| Effective time or separate clock sample | Use `time_budget()` (Go [TimeBudget](../reference/go/Door-TimeBudget.md)). Read `sampled_at` (Go `SampledAt`) from the same result as the remaining duration and limiting source. C accepts null timestamp outputs. |
| Styled integer retry | Use [od_read_integer](../reference/api/od_read_integer.md) with final attribute `-1` to inherit. C++ takes an optional final attribute. Go uses `IntOptions.InvalidAttribute` and Rust uses `ReadOptions.invalid_attribute`. Python keeps `invalid_fg`. |
| Pause variants | Use `PauseOptions` in [Go](../reference/go/Door-Pause.md) and [Rust](../reference/rust/Door-pause.md). Set `Inline` or `inline` to suppress the newline. C++ accepts optional newline and attribute arguments. |
| Positioned canvas | Use [od_canvas_present](../reference/api/od_canvas_present.md) or `Present` in Go with final column and row. Rust `present` takes a final tuple. Pass zeroes for the upper left. C++ and Python still default to that origin. |
| Simple or native file lock | [od_lock_file](../reference/api/od_lock_file.md) takes a native path, strategy and optional diagnostic. Windows C paths are wide strings. C++ accepts a filesystem path. Pass the strategy last in Go `LockFile` and `TryLockFile` or Rust `FileLock::acquire` and `try_acquire`. Choose portable for the former default. |
| Text fitting with or without substitution | Use [FitText](../reference/go/FitText.md) with a replacement byte in Go and [Terminal::fit_text](../reference/rust/Terminal-fit_text.md) with an optional byte in Rust. Pass `0` or `None` respectively to omit unrepresentable characters. |
| Unix EOF switch | Use [OD_EOF_DISCONNECT](../reference/constants/session.md#od_eof_disconnect) in C, `EOFDisconnect` in Go, or the explicit EOF policy in C++, Rust and Python. Clearing the bit restores connection-dependent handling. |

For this trial keep the same game policies and fixtures. Compare the
original save keys, caller output, last queued command, shutdown reason
and returned files. Include an accounting failure during disconnect and
verify that both outcomes remain visible. Record which source edits were
necessary and flag any behavior you could only recover with a workaround.

## Updating from SDK revision 6

To log why a BBS update failed, read the diagnostic after shutdown
returns. Check the category to distinguish a stale file from an I/O failure. A changed primary can prevent a companion update.
Log the affected path and system error when available. Preserve the
original shutdown reason alongside the diagnostic.

| Interface | Completed accounting result |
| --- | --- |
| C | [od_get_writeback_info](../reference/api/od_get_writeback_info.md) |
| C++ | [door::writeback_info](../reference/cpp/door-writeback_info.md) |
| Go | [LastWritebackInfo or Door.WritebackInfo](../reference/go/Door-WritebackInfo.md) |
| Rust | [opendoors::writeback_info or Door::writeback_info](../reference/rust/Door-writeback_info.md) |
| Python | [opendoors.writeback_info or door.writeback_info](../reference/python/Door-writeback_info.md) |

**Wildcat compatibility.** If the host replaces an active `SYSINFO.DAT` or
`USERINFO.DAT` during play, SDK 7 can detect the change before it prepares
the return. SDK 6 reported native code 8
([`ERR_GENERALFAILURE`](../reference/constants/errors.md#err_generalfailure)).
SDK 7 reports code 4
([`ERR_FILEOPEN`](../reference/constants/errors.md#err_fileopen)) when this
earlier check catches the change. Both preserve the replacement.
A changed primary can still give either code depending on when it changed.
Use the structured category and path to identify a stale file. See the
[combined disconnect and writeback example](../reference/api/od_get_writeback_info.md#example).

### Consumer checklist

* **Golf** — compare `set(fields::info_path, ...)` with `drop_file()`.
  A malformed companion should throw a catchable error. Correct the
  file and retry. Verify opt-out and the [installed SDK check](cpp.md#build-hello).
* **Sherlock** — pass `Setup.Arguments` with `-N 4` on direct and saved
  launches. Check that bad companions return an error and deferred cleanup
  runs. Native argument processing already claims the initialization attempt.
* **Iron Ox** — check space- and tab-padded negative DOOR32 minutes.
  Debit one minute from tab-prefixed 3609 seconds and expect 3549.
  Repeat with a fractional CHAIN balance.
* **Potshop** — retry the same synchronous `Door` after correcting a companion
  preflight failure. Use a fresh `AsyncDoor` for an asynchronous retry. Check continuation bytes and distinguish a busy staging
  file from a replaced primary after disconnect.

Keep the existing Wildcat companion and save-key policies. Test with
private copies of caller data and record changes in returned files.

## Updating from SDK revision 5

**Check historical saves first.** [Wildcat companions](launcher-options.md#wildcat-companion-files)
can change an alias, caller capitalization and graphics. Disable companions
if your saves depend on the primary alone. Test against disposable copies
before changing account policy.

| Consumer | Checks for this revision |
| --- | --- |
| Iron Ox | Reduce `+309.75` seconds by one minute and expect `249.75` in CHAIN. Check integral seconds in DOOR.SYS, trailing spaces on ports and an expired DOOR32 caller with `-3` minutes. |
| Sherlock | Remove or replace a saved Wildcat primary before opening. Change the balance and verify that shutdown reports the refused return without modifying the companion. |
| BBSGolf32 | Catch ambiguous, inaccessible and malformed companion errors on direct and saved launches. Retry after correction. Try the [SDK probe](cpp.md#build-hello) with an older text.hpp alone. |
| Potshop | Disconnect after replacing a primary. Check both carrier loss and a nonzero writeback error. Compare direct and inspected startup with identical physical records. |

The [writeback result](../reference/api/od_get_writeback_info.md) is separate
from the exit reason. The result is pending until shutdown finishes. C
returns -1, Go returns false for the second value, and C++, Rust and
Python return an empty optional or `None`. A completed code of zero
includes intentionally skipped updates.

Legacy line-oriented inspection and writeback use physical file boundaries.
An embedded byte 0x1A is data. The existing DOORDROP.INI reader retains its own end-of-file rules. Keep records within their line limits.
DOOR32 accepts [signed 16-bit minute balances](launcher-options.md#door32-minute-syntax).
A nonpositive value follows
normal timeout policy.

## Updating from SDK revision 4

* **Sherlock** — compare direct and saved remote DOOR32 launches with node
  zero in a UTF-8 locale. Both should use CP437 by default. Test both
  directions of a `BBSDEV_DRP` conflict with the default file and a
  `BeforeInit` socket followed by `LaunchStandalone`. Confirm ordinary
  validation failures leave the initialization opportunity available.
* **Potshop** — try `9223372036854775850` in GAP and Wildcat. Expect the
  complete source number and a legacy number of 42. Check no-op, edited,
  disconnected and stale-file returns. Try [scripted DOORDROP and half-close](../reference/python/testing.md#doordrop-and-orderly-eof).
* **Iron Ox** — repeat type-1 socket hangup, padded and explicitly positive
  ports, CHAIN fractional or signed seconds, and 19- and 20-line TriBBS.
  Rely on input processing to drain queued commands after carrier loss.
* **BBSGolf32** — check the [installed SDK](cpp.md#build-hello), temporary
  record strings, moved-from records and single-character CP437 conversions.
  Compare old and new saves with the same launcher and account policy.

### Account and return compatibility

Legacy decimal fields in GAP, Wildcat, CHAIN, TriBBS and SFDOORS retain
up to 254 digits. The historical account field takes the low 16 bits
even when the number exceeds the host's signed integer range. This can
**change a legacy save key** that depended on overflow. For example,
an old projection of 65535 can become 42. Check existing records and
resolve collisions explicitly before migrating. Leading zeros remain
part of the source number. DOOR32 retains its published range of
0 through 2147483647 and uses minutes, including when a producer may have
used a placeholder account or a different time unit.

Exercise [companion discovery](launcher-options.md#wildcat-companion-files)
on both startup paths. Preserve a copy of each input and compare every byte
after an unchanged session. Repeat with a single deliberate edit and with
a host replacement during play. The last case must leave the replacement
alone. For application-owned returns, disable writeback.

## Updating from SDK revision 3

Use clean, separate builds for the two revisions. The released 6.4.0
interfaces remain available. Two development interfaces have changed.

* **Sherlock** — replace `LaunchOverrides.Local` and `LocalSet` with
  `Mode`. The zero value is `LaunchInherit`. Set `LaunchDiscover` to clear
  a standalone default, or `LaunchStandalone` to ignore a lower-priority
  path or endpoint. Verify legacy `Config{Local: true}` ignores both a
  valid and a missing path, including at a numbered node. Check deferred
  cleanup runs. Use `ConfigEx` for explicit node zero plus a drop file.
* **BBSGolf32** — change inspected field reads such as `record.name`
  to `record.name()`. Assign a second record to a populated optional and
  check the saved identity during launch. Use the [C++ SDK probe](cpp.md#build-hello)
  and try stale C++ headers with matching revision 4 C files.
* **Potshop** — compare direct and inspected DOORDROP startup with
  USER_NUMBER=42 alone, neither field, and USER_KEY=42 with the same
  number. Expect source IDs "42", "", "42" and key flags false, false,
  true. Check legacy IDs separately. C callers can request the flag
  alone with [the launch query](../reference/api/od_get_launch_info.md).
* **Iron Ox** — on a DOOR32 type-2 socket send `xq` and immediately
  half-close the peer's write side. Poll between reads. Check both keys
  arrive once and automatic carrier loss follows the last key if the
  door stays open. Compare a raw socket, Unix stdio and the
  [incomplete UTF-8 case](../reference/rust/DoorBuilder-eof_policy.md).

## Updating from SDK revision 2

Do a clean rebuild. The development-only prompt record now uses a
32-bit Unicode scalar for cancellation. The released 6.4.0 layouts stay
unchanged. Check [`OD_API_REVISION`](../reference/constants/general.md#od_api_revision) in C and C++, `APIRevision` in Go or
`API_REVISION` in Python and Rust. For installed SDKs also run the
[compile and link check](cpp.md#build-hello).

* Active launch snapshots use `source_id`, `source_number` and
  `has_source_key` (Go uses `SourceID`, `SourceNumber` and `HasSourceKey`).
  The key flag distinguishes a launcher key from a fallback, including
  when both strings are identical. Use these for [new save identities](launcher-options.md#choosing-a-format).
  Keep existing save keys for this trial. Compare blank, zero, padded and
  large account numbers. Inspected names preserve original spelling.
  The active user’s name bytes can reflect formatting and subsequent edits.
* Treat an inspected record as read-only. Go uses accessors such as
  `record.Name()` and `record.Number()`. C++ uses `record.name()` and `record.number()`. Rust
  exposes borrowed fields through `Deref`. Use explicit overrides for
  intentional changes. You can inspect a command-line path and launch
  from that record. The saved contents take precedence.
* Validate explicit endpoints and local stream settings before opening.
  A known Telnet connection conflicts with local stdio. For deterministic
  checks use a saved record. A path by itself can be replaced, and legacy
  startup can accept files outside strict inspection. Native initialization
  errors can still end the process. One native attempt is allowed per process.
* Test full-screen layouts against the geometry snapshot. Terminal rows
  may reflect the BBS page length. For example, 23 lines per page can
  coexist with an 80×25 display.

## Where to start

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

## Iron Ox

On a UTF-8 stream with replacement decoding, send `C3 71` then EOF.
Read U+FFFD, service the kernel with `poll()`, then read `q`.
Expect disconnect only after the replayed key. Compare the normal CP437
path and strict decoding. Try `eof_policy(EofPolicy::Disconnect)` and
`EofPolicy::ConnectionDefault`. Confirm an incompatible inspected Telnet
launch returns an error before a later valid launch.

Inspect TriBBS ports `00` and `01`. Expect local and serial respectively,
with the original endpoint spelling. On Unix use
[`eof_policy(EofPolicy::Disconnect)`](../reference/rust/DoorBuilder-eof_policy.md)
alongside local stdio for a type-1 raw socket. Send a last key, then close
the peer's write side. Expect the key before carrier-loss shutdown. Repeat
with the option omitted and confirm the local session remains active.

Repeat direct and inspected DOOR32 and TriBBS launches with 33 through
35 bytes in each name and CRLF endings. Check node, time and writeback.
Inspect a negative CHAIN balance after exit. On a saved record compare
`transport()`, [handle()](../reference/rust/DropRecord-handle.md) and
[baud_rate()](../reference/rust/DropRecord-baud_rate.md). Repeat type 1
with both a raw stream socket and a serial descriptor on Unix. Choose
locality explicitly and check that the launcher retains ownership.

* Replace the private exit-reason lookup and retained control pointer with
  [the saved snapshot](../reference/rust/Door-exit_info.md). Read
  `opendoors::exit_info()` inside the existing hook or after an operation
  reports session end. The snapshot includes the restored minutes and the
  graphics flags in effect at exit.
* For an existing Unix stdio stream that the game classifies as local,
  set [local_stdio(true)](../reference/rust/DoorBuilder-local_stdio.md).
  Compare a numbered COM port with zero baud, COM0, a DOOR32 type-1
  descriptor and a remote caller.
  Check node, reservation identity, EOF and pipe prompt delivery. This
  choice preserves the stream and caller. Use
  [set_silent](../reference/rust/Door-set_silent.md) for local display.
* Compare [original fields](../reference/rust/DropRecord-source.md)
  before applying the game's freshness and speed rules. Use
  `DropRecord::read` for a known format under a nonstandard name.
  Test a DOOR32 file with extension lines. When a launcher leaves
  the account blank, use [explicit compatibility](../reference/rust/DropOptions-allow_blank_account.md)
  and check the source number before trusting a legacy numeric ID.
  Try a DoorWay file with port -1 and mixed-case DORINFO1.DEF beside
  EXITINFO.BBS.
* Test `wildcat_companions(false)`, `initial_rip_clear(false)` and
  `drop_file_writeback(false)` separately. Check the RIP capability,
  restored exit snapshot and all primary and companion bytes after
  disconnect. With writeback disabled the game owns any disk updates.

### Service a contended save

Keep DOS byte-range locking in Iron Ox. Pass a closure to the retry
loop in the save layer. It borrows the active door on its opening thread
between acquisition attempts. This example takes a nonblocking attempt
returning a guard on success and uses Escape to cancel.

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
exit snapshot for cleanup. Never run this closure in an OpenDoors
callback. See the [Rust trial](../development/behavior-audit.md#phase-3-feedback-from-the-rust-port).

## Sherlock

Test a local default with `--local=false` and a programmatic local
override with a lower-priority drop path. Check the selected caller and
cleanup. Cancel a prompt with CRLF, then type an explicit nondefault
answer. Repeat with a Unicode cancel rune. Use the sampled elapsed time
and budget from the same call for deadline comparisons.

Check that a plain clear after emulated SGR succeeds and sends a form feed.
Use `budget, err := d.TimeBudget()` and `budget.SampledAt` to associate remaining seconds
with the session clock, and `d.LaunchInfo()` to get locality and format.
Check [standalone versus BBS console](../reference/go/Door-LaunchInfo.md#example)
and [rounded time comparisons](../reference/go/Door-TimeBudget.md#example).
Try a [synchronized disconnect](../reference/python/testing.md#synchronize-a-disconnect)
during an investigation and verify the interrupted attempt is saved once.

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

Use [TimeBudget](../reference/go/Door-TimeBudget.md) to decide
whether another round will fit. [ClearDoorDeadline](../reference/go/Door-ClearDoorDeadline.md)
removes the runtime limit. Check `Source` before interpreting a zero
duration. Test a shorter BBSDEV deadline and a DOORDROP limit in seconds.

* Try expiry inside `PageSysop`. Check `LastExitInfo` for `ReasonDoorLimit`.
  After five charged minutes from a 45-minute file with a 20-minute cap,
  expect 40 minutes back. Use `SetTimeRemaining` only for actual balance changes.
* Use `ReadCP437` for fixed-size records and `ReadChar` for a printable key
  or Enter. A read deadline uses the session clock. It limits that one prompt.
  A door allowance continues across prompts and native blocking calls.
* Use `ReadOptions{Discard: true}` for permissive CP437 lines and
  `ReadOptions{Controls: true}` for Backspace or other control responses.
  Use `d.ReadChar(od.ReadOptions{Controls: true, CP437Only: true})` to
  skip unmappable characters as well. Remote DEL remains extended Delete.
  Warnings can arrive during a read. Keep that read active. The prompt
  preserves the answer, including masked and hidden input. If your
  message moves the cursor, include any needed cursor restoration.
* Start a `Pager` with the header's line count. In the continuation handler
  use [Pause](../reference/go/Door-Pause.md) with `od.PauseOptions{Inline: true}`
  for an inline prompt. To accept nonzero control keys and skip extended
  keys, use `ReadChar` with `Controls`. Choose abort, advance or nonstop
  in the game.
  Feed pre-wrapped CP437 files or buffers and call `FinishPage` at EOF. See the [loop](../reference/go/Door-PageChunk.md).
* Test a disconnect during an investigation. Protect the post-session rating
  update with a [dedicated lock file](multinode.md#independent-file-locks).
  All cooperating programs need to use the same locking convention.
  Check timeout separately from an OS failure with `errors.As` and
  `*os.PathError`. Verify a missing parent directory reports the path.
* Repeat the [BBSDEV caller trials](../development/behavior-audit.md#scripted-caller-results)
  and [DOOR32 launches](../reference/python/testing.md#type-2-door32)
  with and without a positional `{handle}`. Compare raw negotiation
  and every split of CRLF. A final bare CR needs one finish call.
* Use `ConfigEx.RegisterFlags` on the application's flag set. After parsing,
  [LauncherFlags](../reference/go/ConfigEx-LauncherFlags.md) preserves
  explicit values. [LauncherSpecified](../reference/go/LauncherSpecified.md)
  distinguishes launcher options even when set to false. Probe an
  untyped numeric endpoint only if the launcher guarantees it is a device
  or a connected stream. The probe cannot tell raw data from Telnet.
  `CanPage` includes the opening minute and excludes the closing minute.

## Potshop

Try the [GAP and Wildcat fixtures](../reference/python/testing.md#doorsys-round-trips).
Compare account 1 with 17 padded to 254 bytes under the same name.
Verify the active account, saved shop, returned account and comma
continuations through both startup paths. Repeat on DOOR32. Check
`Selection.selected` before acting and verify that a fresh Door has no
exit snapshot even after another Door has finished.

Compare line 26 before launch and after exit for GAP and Wildcat DOOR.SYS.
Include `00017`, `65535`, `65536` and `65578` in direct and inspected
launches. The original account text should survive an unchanged session.
Keep existing save keys. For [DOOR32 fixtures](../reference/python/testing.md#type-2-door32)
compare `user_id=""`, `user_id="0"` and the node default.

```python
from opendoors import Color, fit_text

label = fit_text(door.user.display_name, 18, replacement="?") or "Player"
door.print_batch([("Player ", Color.GREEN), (label, Color.YELLOW)])
door.println()
choice = door.answer("PHTQ", default="P", echo=True, newline=True)
price = door.read_int(5, 20, default=11, invalid="Choose 5 to 20. ", invalid_fg=Color.YELLOW)
door.pause("Already installed. Press any key.", fg=Color.YELLOW)
```

Use `door.launch_info.source_number` to compare original accounts with existing
save keys. Verify that a Wildcat alias survives both startup paths and
that distinct extension lines survive close. A valid mask is silent with
echo disabled. Catch `InvalidInput` to distinguish invalid responses
from programming errors when handling retries manually.

Test `0200` at the price prompt, then enter a valid price. Try an accented
caller name in both composed and decomposed forms and an unrepresentable
name. Choose a fallback appropriate to the caller. Python normalizes to NFC.
Compare [batched artwork](../reference/python/Door-print_batch.md) with
individual writes on ANSI and plain terminals. Count bytes and attribute
changes before stripping ANSI. Check that the final color is restored.

Use the [single-page selection loop](../reference/python/Door-select_page.md)
to fetch eight rows at a time in a stable order. Set label and prompt
attributes and the P, N and Q legends. On navigation fetch the requested
offset. On selection use the absolute index and on cancellation expect
`None`. Test a short last page and an index beyond 65,535.

Give each player an [explicit test account](../reference/python/testing.md#multiplayer-fixtures)
even if their names differ. Use `result.text(strip_ansi=True)` for text
assertions and `result.transcript` for protocol checks.
Use `door.supports_color`,
`door.supports_cursor` and `door.terminal.fits(78, 22)` for layout decisions.
Use [one argument parser](../reference/python/Door-from_namespace.md) to
show help or run maintenance without opening a session.

## BBSGolf32

Repeat ordered discovery as an unprivileged user with a preferred symlink
behind an inaccessible directory and a valid second caller. Also test
a dangling link and a readable directory with no search permission.
Verify I/O failure, path, underlying error and absence of any save for
the second caller. Check `d.geometry().fits(80, 24)` with a 23-line
page and use `canvas_origin{.column = 8, .row = 3}` for a test frame.

Shrink the local console between measuring it and parking the cursor.
If [try_set_cursor](../reference/cpp/door-try_set_cursor.md) returns false,
recenter on the next frame. Check repeated rapid resizes. On Unix put a
preferred BBSDEV.DRP next to a valid DOOR32.SYS. If the process cannot
read the preferred record, expect an I/O error. If group permissions
allow it to read the file, expect the BBSDEV caller.

Enlarge a local console from 80×24 to 96×30 and park the cursor in the
new area. Shrink and repeat. Confirm application subwindows keep their
own bounds. Assign a `file_lock::try_lock` result into an occupied optional
and check that the old lock is available. Compare a missing directory
with an unreadable one and an ordinary file used as a directory.

Use the [installed SDK revision check](cpp.md#build-hello) from `cpp/CMakeLists.txt` when selecting an
installation. Compile against the headers that accompany the library.

```cpp
using namespace opendoors;
auto caller = drop_record::find(directory, {drop_format::bbsdev, drop_format::door32});
auto original = caller.source();
```

* Supply Golf's full preference order. Only a missing format advances the
  search. Catch [drop_error](../reference/cpp/drop_record.md) and check
  `kind()` for ambiguity, malformed files and I/O failures. For an explicit
  BBSDEV path use `drop_record::read(path, drop_format::bbsdev)`.
* Validate `original.baud` before startup. Check `original.local_display`
  separately from runtime silence. Preserve the source namespace, account
  above 65535, mixed-case handle and long UTF-8 name. Pass the inspected
  record to [run_from](../reference/cpp/door_builder-run_from.md) for
  scoped cleanup. Startup uses the saved data. Apply changes through
  launch overrides.
* Measure [physical_size](../reference/cpp/door-physical_size.md) separately
  from supplied geometry and page length. Try a smaller console. Follow
  the [shortcut example](../development/behavior-audit.md#bbsgolf32)
  to release the local arrows. Check [arrival times](../development/behavior-audit.md#frame-timing)
  during replay, a delayed poll and a delayed suffix. Zero is valid.
* Try the [standalone editor and retained screen](../development/terminal-services.md)
  independently. Cancel and reopen the editor before game startup. Compare
  a complete frame, an unchanged one and a small update on both displays.
  Exercise resizing, unsolicited output and classic fallback. For existing
  raw output use [append_utf8](../reference/cpp/append_utf8.md) to encode
  each scalar once.
* Compare centered presentation at 80×24 and 160×48 using a single
  80×24 grid. Check [effective capabilities](../reference/cpp/door-capabilities.md)
  before picking the palette and glyphs. Measure initial and incremental
  output, then move the origin and clear any vacated cells in the game.
* Try [try_lock](../reference/cpp/file_lock-try_lock.md) for immediate
  maintenance admission. Check both ordinary contention and a missing
  directory.
* Test [native locking](../reference/cpp/file_lock.md) against the existing
  game process in both directions with private data. Check the locked
  range, filenames and crash recovery on each target before mixing writers.

## Feedback for phase 3

For each workaround, record whether it could be removed and any behavior
that changed. A small caller script, input bytes, terminal profile, drop
format and before-and-after file values make differences reproducible.
Use invented caller IDs and a private copy of the game data.
