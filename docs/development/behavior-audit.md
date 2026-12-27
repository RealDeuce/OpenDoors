# Cross-language behavior audit for 6.5.0

Can a C, C++, Go, Rust or Python door receive the same caller, perform the
same operation and leave the same state behind? For each claim, specify the
input, what the door observes, what the caller receives and what persists.
Some APIs intentionally give different answers.

This audit covers the unreleased 6.5.0 checkout. The starting examples are
Iron Ox (Rust), Sherlock (Go), Potshop (Python) and BBSGolf32 (C++).
The fixtures are synthetic. Running them requires neither game sources nor a BBS.

## Trials of 0be0454

All four ports recommended an API freeze after their SDK 8 trials on
FreeBSD. Existing saves and caller transcripts matched SDK 7. Golf
reported that losing carrier between a native poll and a binding status
check could cause explicit cleanup. The exit snapshot then reported
explicit exit even though the operation failed because of carrier loss.

The shared `poll-close` case exposed another consequence. Native C
returned the final Escape before shutdown, while all four SDK 8 bindings
could stop polling before that key became available. The revision 9
readers let the kernel decide when buffered input is exhausted. A
separate C++ test covers detection disabled by the door.

## Trials of 423ca90

All four FreeBSD consumers recommended stabilization. They reported stable
gameplay, saved state and successful compatibility trials against older
consumers. Golf and Sherlock found two ways to bypass companion validation
through alternate launcher interfaces. Iron Ox reproduced accounting loss
with tab padding and a rejected padded negative minute balance. Potshop
confirmed the independent shutdown result and identified fixture and
reference discrepancies.

Three consumers requested more context for failed BBS updates. The
[revision 7 diagnostic](../reference/api/od_get_writeback_info.md)
preserves the previous integer query and distinguishes the affected host
file from the file an application expected to update.

## Trials of 007cbf8

The four FreeBSD trials confirmed unchanged gameplay and the corrected
overflow projection. Golf found that companion discovery could change a
name-based save key or disable ANSI. It chose primary-only identity.
Golf also caught fatal companion discovery errors and a stale C++ header
that passed configuration. Sherlock demonstrated a missed accounting
failure when a saved primary disappeared before startup. Potshop needed
the writeback outcome after carrier loss. Its synthetic 0x1A case exposed
different record boundaries between readers. We have no evidence that a
host deliberately writes this marker. Iron Ox showed that a leading plus
sign lost the seconds remainder and that port padding and expired DOOR32
balances could prevent startup.

[Revision 6](roadmap-6.5.md#sdk-revision-6) covers these findings. Retest
both primary-only and companion-enabled policies with existing save keys.

## Trials of 207fc6c

All four consumers reported passing FreeBSD gameplay tests against revision
4. Iron Ox and Golf confirmed delivery of commands immediately before
orderly socket EOF. Golf's carrier-first loop still discarded queued keys
until the game switched to input-driven shutdown. Sherlock isolated three
launcher defects. Potshop demonstrated that signed conversion overflow
could select a different legacy account even with an intact source number.

[Revision 5](roadmap-6.5.md#sdk-revision-5) addresses those cases. The
cross-language comparison passed 318 checks, including 285 session
scenarios. A writable GAP file stays present through the saved launch.
Separate tests replace it while the door is running and require a shutdown
error without any change to the replacement.

### Limits of historical evidence

The 26 December review supplied 273 generated fixtures. These include
reconstructions from producer code, published examples with substituted
personal data and synthetic boundary cases. The review's own trials and
our replay used private files. No complete original BBS ran. Synchronet
demonstrates one compatibility profile and cannot establish a format's
original definition. A matching width or filename alone cannot identify a
producer. In particular, a SYSINFO overlay cannot authenticate a caller.

Keep published DOOR32 minutes even when another producer may use seconds.
Preserve unknown fields without inferring permission to edit them. Use the
[host update policy](../reference/api/od_exit.md#host-updates) for supported
changes. Captures and return-reader evidence from original GAP, Wildcat,
WWIV, TriBBS, SPITFIRE, QBBS and RemoteAccess releases remain valuable.

## Trials of c6120e2

All four doors passed their ordinary FreeBSD trials. Sherlock found that
a legacy local configuration could still select a drop file. Potshop
observed a spurious empty key for DOORDROP. Iron Ox found intermittent
loss of the last command on a Telnet half-close. Golf demonstrated that
the C++ SDK probe accepted stale binding headers.

The [revision 4 regressions](roadmap-6.5.md#sdk-revision-4) cover those
reports. The native and installed C++ suites passed 177 and 92 cases.
The native Telnet test also passed 50 repetitions at each of two baud
settings. The SDK probe accepted matching files and rejected revision 3,
stale C++ headers, a stale C header and a stale library in separate builds.
The FreeBSD headless comparison passed 318 checks. The new Rust loopback
test failed on Telnet with revision 3 and passed on Telnet and raw
sockets with revision 4.

## Trials of 7c4370f

All four ports reported successful ordinary sessions on FreeBSD. The edge
cases still blocked stabilization. Potshop reproduced a 254-byte account
collision. Golf admitted a lower-priority caller through an inaccessible
symlink. Iron Ox lost an interrupted UTF-8 key after a kernel poll.
Sherlock reproduced local choice conflicts and a pending LF after
cancellation. The [revision 3 regressions](roadmap-6.5.md#sdk-revision-3)
track the upstream checks.

On FreeBSD the headless comparison passed all 318 checks, including
285 session scenarios and five example doors. The native and installed
C++ suites passed 177 and 92 cases respectively. The revision 3 SDK probe
accepted the matching installation and rejected revision 2 and both
mixed header and library combinations. Targeted native owners passed on
FreeBSD, x64 MinGW under Wine and 16-bit and 32-bit Watcom under DOSBox.
These checks do not cover native Windows or physical serial devices.

## Evidence and limits

The native acceptance inventory lists symbols, constants, types and fields.
The C++, Go and Rust contract tables assign operations to adapters and tests.
Python's surface tests compare its public API with Rust and the manual. Keep
those checks. A row for a parser cannot establish that a door can inherit a
socket, just as a row for an input editor cannot establish how it handles LF.

Run the shared checks from a full checkout on a POSIX host.

```sh
python3 tests/behavior/check.py
```

Use Python 3.11 or newer, CMake, C99 and C++20 compilers, Go 1.26 or newer
with cgo, and the Rust toolchain required by the checkout. The Python crate's
locked Cargo dependencies must already be cached. The build runs offline in
a temporary directory. The C and C++ programs link a fresh static console
library. Go builds its bundled backend. Rust links the safe crate built for
the Python extension. Python imports a private copy of that extension and
the checkout's Python package.

To repeat one case, add `--case edit` or specify `--case` several times.
Invalid portable arguments are checked on every run. On an X11 host
with local display build prerequisites, run the following on a private
display to include a window. This builds and installs a shared SDK in the
temporary directory for all five clients.

```sh
python3 tests/behavior/check.py --x11
```

Each consumer in `tests/behavior/testdata` uses the public API. The runner
starts a new process for each session, waits for the actual prompt before
sending input, compares wire bytes and session observations with explicit
expectations, and inspects the file after shutdown. C uses
[explicit overrides](../reference/api/od_set_overrides.md). The other four
use [portable arguments](../guides/launcher-options.md). The historical C
parser retains its own spelling, precedence and process-exit behavior.

`tests/behavior/scope.tsv` assigns every native function and personality
function to a review area. A case name identifies **partial evidence** for
that precise comparison. An `open` row awaits review. An `isolated` row
records a separate review with narrower evidence. The checker rejects
missing, duplicate and stale functions or scenario references and reports
the current counts. Existing per-language and platform tests remain
separate evidence.

The suite exercises each scenario in five languages, six invalid
invocations and combined help in four portable parsers. It also launches
the five Hello examples through the public [caller harness](../reference/python/testing.md). It does not measure complete field or flag coverage,
async behavior, third-party installations, Windows or DOS. The Linux job in the Python
workflow runs the combined check with the locked dependencies already
prepared for the extension.

## What the tests establish

The instrumented sessions use a path longer than 59 bytes, conflicting launcher environment
values, an explicit zero security level and a 20-minute time limit. Each
consumer checks the connection type, reads the live caller and terminal,
changes silent mode twice, prints literal text containing an accent, a
backtick and a percent sign, and reads the final shutdown snapshot.
Except on disconnect or timeout, the door waits for a choice from the caller. The answer reader skips invalid input and returns the matching uppercase choice without echo.

| Case | Additional observation |
| --- | --- |
| `editor` | A controlling terminal accepts a frame, split Up and an accented key. Close, reopen and start the door with redirected standard input intact. |
| `canvas` | Query capabilities before drawing. Compare indexed UTF-8 and classic Telnet packets, moved and repeated frames, right-edge and offscreen clipping, and replacement of a wide glyph. |
| `batch`, `batch-plain` | A batch preserves literal cells while reducing repeated colors. The `literal` and `fallback` cases check inline pauses with and without color. |
| `on-demand` | Navigate and cancel with custom AVATAR labels and prompts beyond 65,535 records. The client supplies only the current page. |
| `page-nvt`, `page-binary`, `page-raw` | Compare every split point and repeated finish with the protocol-specific transcript. |
| `choices` | Up satisfies an any-key pause. The Enter pause ignores x. An invalid digit on the last page is skipped, navigation preserves the original index, and Q cancels. |
| `pager` | An in-memory header ends with CR and the file starts with LF. Resume, form feed, nonstop and abort produce an exact transcript. |
| `native` | Unix tokenization keeps quote marks and splits quoted whitespace. Go omits the executable slot. C, C++, Rust and Python retain an empty slot. A separate native `-MAXTIME 6` limits play to six minutes with 45 restored. |
| `config` | A required file supplies `MaximumDoorTime 8`. Eight minutes are visible during play and 45 after shutdown. |
| `telnet` | DOOR32 type 2 takes the session from node 0 to 1. A UTF-8 host locale leaves the remote CP437 prompt intact. Both BINARY directions start enabled. CR and escaped IAC arrive on the wire. A STATUS report changes BINARY to receive only. |
| `legacy` | A raw socket replaces an unusable type-2 DOOR32 connection. Caller data survives. Node zero becomes one. The 45-minute balance is restored at exit. The full path reads back intact. Unix host hangup leaves socket carrier up. Suppressing unsolicited output leaves the explicit prompt visible. |
| `handle` | Before startup the stream probe identifies the socket and rejects the diagnostics pipe. Explicit device mode still wins. Native acceptance also probes a null device and sends through the borrowed socket afterward. |
| `primary` | Skip SYSINFO.DAT, restore the 45-minute primary balance and rewrite DOOR.SYS. |
| `readonly`, `readonly-lost`, `readonly-limit` | Keep both files byte-identical while using the companion's 27 minutes. Check normal return, loss with RIP active and no startup clear, and expiration during paging after a five-minute adjustment. |
| `local-serial` | Use an inherited Unix pseudoterminal on DOOR32 type 1 with zero baud. Keep node 7, caller and file. Verify the prompt and reply use that descriptor and stdout stays empty. |
| `local-stream` | Use a numbered Unix stdio caller on node 7 with the display off. Verify prompt delivery and read-only startup. The native EOF tests also compare classification and default writeback. |
| `edit-warning`, `mask-warning`, `silent-warning` | Send an unrepresentable scalar and excess input, wait for the warning and finish editing. Backspace removes the last accepted byte and the answer is `aX`. The mask and silent cases expose no answer bytes. The next character reads skip paired LF and Up and accept Backspace and Ctrl-E. |
| `deadline` | A deadline at session time zero expires inside the setter with custom text and restores all 45 minutes. The `readonly-limit` variant checks custom text during operator paging and `hostcut` checks the earlier host budget. |
| `poll-close` | Send x and Escape, then half-close the socket. Tight polling must return both keys once, in order, and record carrier loss. |
| `lost` | Application security 18 wins over argument 0 and file 42. The peer disconnects after RIP setup. Polling ends the session, silent changes fail, and the snapshot retains carrier loss, errorlevel 1, no hangup request, 45 minutes and ANSI plus RIP. |
| `gap` | DOOR.SYS supplies 45 minutes. The door sees 20 and explicitly reduces it to 15. Writeback is 40 minutes and 2400 seconds. Node, caller, location, security, graphics, port and rows revert. The wire includes the AVATAR yellow attribute. |
| `bbsdev` | The opaque UTF-8 ID survives a username override. Raw UTF-8 for 雪 followed by normal display of Renée arrives exactly once. The record stays byte-identical. |
| `doordrop` | A 115-second host budget limits the reported balance to two minutes despite a 20-minute request. The read-only record stays unchanged. |
| `idle` | With unsolicited output suppressed and no input, a one-second inactivity timer ends a blocking read. The snapshot reports reason and errorlevel 4, hangup requested and 45 minutes left. |
| `expired` | Setting the active 20-minute balance to zero ends a blocking read despite suppression. Reason and errorlevel are 3, with no hangup and 25 withheld minutes restored. |
| `notify` | A host hangup after an answer ends a remote stdio session on node seven while stdin remains open. The snapshot reports carrier loss. |
| `render` | The accent in `é雪` survives CP437 conversion while the unsupported character becomes a question mark. A literal percent, repeated accent and single byte retain the expected cells. A split ANSI cursor command places `YZ` at row 3, column 2. |
| `operator` | A disabled Unix display rejects a bitmap, personality selection and status-line changes. Input continues after all three errors. |
| `bitmap` | With `--x11`, present an indexed 32×24 frame, hide and show the pointer, poll once and close the surface. The remote connection still accepts the next answer. The test does not sample displayed pixels. |
| `chat` | The availability query observes disabled and equal-endpoint policies without input. On a plain terminal an empty reason cancels a page. A separate pre-chat callback declines entry. Cleanup still displays the end message, runs the after-chat callback and leaves the next key available. |
| `menu` | A plain file supplies an ANSI caller's missing banner variant. Only the requested section appears. The file list includes a missing archive. Lowercase `q` selects uppercase `Q`, then the second popup choice is 2 in C and 1 in each binding. |
| `services` | A literal log message appears once after shutdown. A shell command writes a file and exits 3 without a launch error. A separate Unix child receives a replacement environment and returns 7. Input works afterward. |
| `screen` | A local snapshot round trip succeeds. After an upward scroll, opening and closing a window restores the covered cells. An extended snapshot restores erased cells at columns 91 and 92 on row 31 of a 100×40 terminal. |
| `edit` | A masked field starts with three characters. Left and Backspace shift a masked character. Escape restores the original value. The multiline editor then returns `Yo` on Ctrl-Z and leaves the next answer intact. |
| `events` | Raising DTR on an open socket returns native error 8. Afterward the eight-bit setting can be changed, the queue cleared and queried, and a remote 🔑, Up arrow and raw NUL read in order. |
| `stdio` | Local node zero works over pipes. The display is not a TTY. With the display disabled and a live Unix stream, autodetection sends ANSI and RIP queries. Neither receives a reply. The caller sees a prompt without a newline or an application flush before supplying input. |
| `lines` | An expired event deadline returns no input. The next reads exercise backspace, CRLF, CR, echo and overflow. At capacity three, typing `0200` returns `020`. |
| `lf` | Given `a LF b CR p`, C's byte editor returns `ab`. The four decoded editors return `a`. The subsequent answer is `P` in both paths. |
| `plain` | A plain terminal reports a color error. An explicit literal print still works and emits no color controls. |
| `identity` | Without dimension overrides DOOR32 yields an 80×23 paging area and an assumed 80×25 terminal. A seven-minute startup cap wins. The test observes the processed name, alias, ID and raw name field, and clears both time adjustment keys. |
| `registry` | A second C process holds a named ticket. An expired absolute deadline leaves a pending ticket. A zero-time attempt fails, cancellation permits a fresh request, and the same name becomes available after the holder shuts down with its ticket outstanding. |

The portable negative cases reject `--graphics on`, `--security 65536`,
`--rows 0`, simultaneous `--handle` and `--socket`, `--time-left 32768`
and an invalid Telnet BINARY mode. The test programs translate C++ and
Rust parameter errors to status 2. Go and Python use their standard command
line parsers. No door opens in these negative cases.

The [Windows console parser](../reference/api/od_parse_cmd_line_cons.md)
has separate native tests for dispatch and subsystem mismatch. C++ uses
the console entry point for an argument vector in a console build. Go,
Rust and Python use it for native argument vectors on Windows. GUI command
tails take a separate path. The Unix comparison cannot verify Windows
[quoting rules](../reference/api/od_split_cmd_line.md) or DOS runtime splitting.

### Operator interfaces

The core comparison covers 92 of the original 112 operations when the
optional X11 client runs. Twenty have narrower evidence. One is the Windows
console parser. The other 19 concern the [personality SDK](../reference/personality/index.md).

* Enabling the multiple personality system installs the selector. The native
  registration and selection tests cover unsupported hosts and dispatch.
  The standard, one-row, PCBoard, RemoteAccess and Wildcat implementations
  have their own isolated action tests. Unix cannot display them.
* The static Windows console SDK supplies eight local drawing operations
  and four status and key helpers. C++ exposes `console` calls directly.
  Go provides a console during the draw callback. Rust and Python use
  a personality context. Do not retain borrowed contexts after callbacks.
  The DLL does not export the static drawing helpers.
* The native tests for these operations live under `unit/cases/ODMulti`,
  `ODStand`, `ODPCB`, `ODRA`, `ODWCat`, `ODScrn` and `ODStat`.
  The binding tests in `cpp/tests/capabilities.cpp`, Go's `TestPersonality`,
  `rust/opendoors/tests/console.rs` and Python's `test_operator` cover
  different subsets. An unsupported result on Unix proves neither the
  Windows rendering nor the lifetime of a Windows callback. Those still
  need target-specific testing.

## Differences a port must account for

| Operation | C | C++ | Go | Rust | Python |
| --- | --- | --- | --- | --- | --- |
| Explicit launch control | [`od_set_overrides`](../reference/api/od_set_overrides.md) | `parse_args` and `overrides` | `ConfigEx.RegisterFlags` and `Overrides` | `parse_args` and `overrides` | `Door.from_args` and `overrides` |
| AVATAR flag | [`user_avatar`](../reference/control/caller.md#user_avatar) | `get(fields::user_avatar)` | `Settings().Caller.Avatar` | `terminal().avatar` | `terminal.avatar` |
| Plain color error | [`ERR_NOGRAPHICS`](../reference/constants/errors.md#err_nographics) | `errc::unsupported` | `ErrNoANSI` | `Error::NoAnsi` | `Unsupported` |
| Input that can accept Enter as a choice | [`od_get_answer`](../reference/api/od_get_answer.md) | `answer_byte` | `Choose` | `answer_byte` | `answer_byte` |
| Post-session result | [`od_get_exit_info`](../reference/api/od_get_exit_info.md) | `door::exit_info` | `LastExitInfo` | `opendoors::exit_info` | `opendoors.exit_info` |
| Time adjustment shortcuts | [`key_moretime`](../reference/control/customization.md#key_moretime) and [`key_lesstime`](../reference/control/customization.md#key_lesstime) | Same names under `fields` | `Settings.Keys` via `UpdateSettings` | `operator_keys` and `set_operator_keys` | `operator_keys` property |

The table gives API locations. Only the observations above have a shared
test. In particular, the byte interfaces differ from the decoded readers.
[Native key input](../reference/api/od_get_key.md) filters LF.
[Go's restricted line reader](../reference/go/Door-ReadLineRange.md)
returns a decoded string and uses a NUL-terminated native buffer. Rust's
byte editor preserves embedded NUL. A decoded editor's capacity counts wire
bytes. Never validate a full number from a silently truncated prefix.

The [named reservation](../guides/multinode.md#named-reservations) lifetime
is tied to the session. Go permits door operations inside
`WithReservation`. Rust borrows the door for the duration of
`with_reservation` and Python rejects door reentry in its synchronous
callback. Python's `reservation` context manager and C++ guards offer a
different scope. Use explicit acquisition timeouts when comparing them.
For example, Python's `with_reservation` defaults to a poll and C++'s
`reserve` defaults to an indefinite wait.

## Port findings

The port reports describe the checkout each maintainer tried. The
[updated migration examples](../guides/porting-6.5.md) and
[verification results](roadmap-6.5.md#handoff-for-phase-3) cover subsequent
changes. See the [latest reports](#trials-of-d01fb00) for the current trial results.

### Trials of d01fb00

All four maintainers tried `d01fb004ddbb` on FreeBSD. These results
precede the SDK revision 2 changes.

| Door | Reported results | Follow-up |
| --- | --- | --- |
| Iron Ox | 56 tests and 200 name-width combinations passed. The last control-block write was removed. | Inspect padded ports and try automatic EOF shutdown on a locally classified type-1 socket. |
| Potshop | 72 tests passed and eight transcripts matched. A clean exit changed DOOR.SYS account 65578 to 42. | Compare original and returned account text. Generate a blank DOOR32 account. |
| Sherlock | All 1,918 budget samples agreed with the configured deadline. Launch queries dropped from 306 allocations to six. | Try the documented launch, rounding and disconnect examples. |
| BBSGolf32 | Normal resizing, SDK detection and lock transfer passed. A rapid shrink could invalidate a cursor move. Unix discovery skipped a preferred file with mode 000. | Try optional cursor placement and check that access failure stops discovery. |

The new `local-eof` scenario runs a local DOOR32 type-1 connection on a
socket, closes the peer's write side and checks the disconnect snapshot.
The `screen` scenario checks a position outside the output window before a
successful move. Both use all five public interfaces.

### Trials of 2ae99de

All four maintainers reported on FreeBSD. Iron Ox passed 49 tests,
Potshop passed 68, Sherlock completed 21 cases and Golf completed 18
rounds. The remaining issues included silent data loss even on a clean
exit. The next trial should compare both the session view and the
returned file. Use copies with distinct values in neighboring fields.

| Report | Library checks for the next trial |
| --- | --- |
| Iron Ox | Compare direct and inspected DOOR32 and TriBBS with LF and CRLF, including full names and aliases. Check CHAIN negative balances, local CP437 placeholders, raw inherited type-1 connections and typed transport values. |
| Potshop | Read the alias at Wildcat line 36 and compare all 52 fields plus three extension lines after exit. Compare legacy save IDs and original accounts. Test retry styling, masking and coordinated nodes. |
| Golf | Grow and shrink the local console, preserve application windows, report directory failures, assign optional guards and detect the installed SDK revision. |
| Sherlock | Check plain form feed after emulated SGR, sampled time, launch classification and paced input. |

The new `identity` assertions compare the inspected endpoint, original
number 65553 and active legacy key `17:Realdeuce`. The `local-raw`
scenario uses a real stream socket with type 1 and explicit local
classification. The `integer` case checks whole-response rejection and
plain fallback. The Python caller test checks the ANSI retry transition,
restored attribute and literal percent sign. The `limit` and `hostcut`
cases compare the sampled budget with a subsequent session clock read.
A timestamp of zero is valid.

### Trials of 67fda28

The following FreeBSD results come from the maintainers. Windows
remains unverified. The CHAIN.TXT fix in `b26d927` follows these trials.

**Iron Ox** passed 43 tests. Enrollment and returning-player transcripts
matched byte for byte. Both socket formats preserved quit and disconnect
behavior. The game removed temporary links and environment changes,
adopted the RIP, stdio and Wildcat controls, and confirmed that disabling
writeback preserves the files and exit snapshot. TriBBS now writes a
reusable 20-line record.

* The `chain` and `inspect-chain` native acceptance tests reproduced
  rejection of line 16 after writeback. They now verify padded
  `2760.00` and the eight characters of `01/01/80` on line 8. Repeat
  with Iron Ox's own file. No recovery of previously truncated dates
  is possible from the shortened field alone.
* At this revision a DOOR32 type-1 descriptor was outside the stdio
  option's contract. The follow-up allows classifying a Unix stream
  as local before reservations start. Preserve the descriptor for I/O,
  leave the caller and node intact and check EOF, writeback and
  descriptor ownership. Keep remote sockets and Telnet unaffected.
* Inspection now permits trailing DOOR32 lines. An explicit
  [blank-account option](../guides/launcher-options.md#validate-before-opening)
  preserves an empty source ID and number, distinct from account zero. Keep freshness, DOS conversions, byte-range locking,
  selective writeback and the save loop in Iron Ox.

**Sherlock** removed its timer and input wrapper. Trials confirmed the
300 versus 301 second warning boundary, uninterrupted editing, hidden
passwords and expiry during the paging prompt. Both DOOR32 launch forms
negotiated Telnet. All tested CRLF splits passed, including repeated
finish after a bare CR. The game keeps its line counting and form feed
rules. Missing and unwritable directories produced OS errors, while
contention produced a timeout.

The maintainer reported no blocker. The probe `08 7F 1B 5B 41 01 5A`
returned `08 01 5A` on BBSDEV and DOOR32. The decoder turns DEL and Up
into extended keys. The [character reader](../reference/go/Door-ReadChar.md)
skips both. The opt-in CP437 character filter skips
unrepresentable input before echo, preserves the deadline and leaves
Unicode reads and bounded integer validation unchanged.

**Potshop** passed 63 tests on Python 3.12. All five changes were
adopted. The title went from 58 to 26 ANSI color commands. Color
restoration, visible text and plain output matched expectations.

| ANSI transcript bytes | Original | First port | 67fda28 |
| --- | ---: | ---: | ---: |
| Title and quit | 1,645 | 1,932 | 1,642 |
| Play and quit | 3,200 | 3,868 | 3,214 |
| Play, help and quit | 6,310 | 7,376 | 6,370 |

The game fetched eight rivals at a time and verified index 65,537 on a
short final page, navigation and Escape. The [extra-row technique](../reference/python/Door-select_page.md#example)
avoids a separate count. Both spellings of Renée rendered correctly.
The game chose Player for an unrepresentable name. The decoded transcript
checks include a DOOR32 Telnet caller. The maintainer reported no blocker.

**BBSGolf32** removed 274 net lines including the Unix editor terminal
implementation. The FreeBSD trial passed 13 installation checks,
all four courses, saved rounds, scoring, economy, three rendering modes,
split arrows during animation, eight simultaneous callers, crash
recovery, maintenance exclusion and editor handoff. Linux, Windows and
PostgreSQL remain unverified.

* Both `inspect-gap` and `inspect-wildcat` reproduced rejection when the
  other DOOR.SYS layout came first. The selected filename now accepts
  any requested layout. A single-format mismatch remains an error.
* The standalone Unix terminal now recognizes split SS3 End. Tests
  exercise DEL and Ctrl-H as the terminal's erase setting and check
  forward Delete separately. A public C++ probe checked both the
  discovery and standalone input paths.
* Golf's indexed clubhouse took 4,613 bytes at 80×24 and 8,400 at
  160×48. Test an explicit canvas origin with the same logical grid,
  including moves, clipping, resize and ownership of the old area.
  Compare bytes for initial and incremental frames separately.
* Check [effective capabilities](terminal-services.md#checking-the-effective-mode)
  before drawing. Confirm classic Windows fallback on a real console.
  The [C++ lock helper](../reference/cpp/file_lock-try_lock.md) returns
  an empty result only for contention. Filesystem errors retain their
  diagnostics.

### Session-independent file locks

In `lost`, a separate C process admits a shared reader from each language
before door initialization and blocks an exclusive waiter. The door retains
two exclusive locks across carrier loss. After the helper is killed the
door acquires its file exclusively, without reinitializing. The same-process
reader lifetime test also runs as `acceptance.file_lock` on Unix and Windows.
DOS has isolated range tests. Cross-host locking depends on the filesystem
and needs separate testing on the target network.

### Iron Ox

Use the [shutdown snapshot](../reference/api/od_get_exit_info.md) after
automatic termination to distinguish carrier loss from other shutdowns.
The restored time is available without retaining a control-record pointer.
Use [runtime silent mode](../reference/api/od_set_silent.md) for subsequent
local activity. Changing the flag cannot recreate an omitted display.
The shared tests cover prompt delivery over a pipe. The zero-baud Unix
stream regressions have separate coverage in `tests/acceptance/stdio_eof_test.c`
and `telnet_binary_test.c`.

#### Phase 3 feedback from the Rust port

Iron Ox reports that four of the five original workarounds are gone.
The [exit snapshot](../reference/rust/Door-exit_info.md) supplies both the
shutdown reason and final minutes and graphics flags. The door can
[suppress local output](../reference/rust/Door-set_silent.md) during play,
and pipe prompts arrive without an application flush hook.

The save layer still calls three native functions while waiting for a file
lock. It has no mutable `Door` reference. One option for the game is to pass
a closure into the retry loop that borrows the door, calls
[`poll`](../reference/rust/Door-poll.md), displays any waiting message with
[`write_encoded`](../reference/rust/Door-write_encoded.md) and checks for
input with [`poll_key_byte`](../reference/rust/Door-poll_key_byte.md).
This closure would run in the game's own loop, outside OpenDoors callbacks.

Separately, Iron Ox still modifies the control record to treat zero-baud
Unix stdio callers on numbered COM ports as local. The TriBBS regression
covers COM0 on node 3. A node number and a port number are independent.
For implicit legacy stdio the generic Unix startup check recognizes COM0.
A zero rate alone can also mean an unknown speed on an open stream.
Local classification affects both shutdown on input EOF and the
[reservation identity](../guides/multinode.md). Iron Ox requests an explicit
choice for an existing stdio connection. Compare a numbered-port caller
with and without that choice and with an explicitly remote connection.
Verify the transport, node, caller fields, EOF handling, reservation
identity and writeback. The [Iron Ox checklist](../guides/porting-6.5.md#iron-ox)
now uses the explicit Unix stdio policy and a compiled retry-loop example.

The follow-up identified a DoorWay round-trip defect. The native writer
emits `-1` for a zero-baud port. Both startup paths now check for a local
session and inspect the writer's output in the DoorWay acceptance tests.
The EXITINFO.BBS test uses a mixed-case DORINFO1.DEF. Unix owner tests
also exercise missing and duplicate companions and directory errors.

Iron Ox wants to retain its DOS byte-range locking, nested save loop,
keyboard dispatch and freshness rules. Its remaining library requests
concern original launch data, optional companion processing, application
ownership of writeback and RIP initialization.

### Sherlock and Potshop

An input wait deadline controls one call. It cannot impose a new session
budget while the kernel is servicing a different call. Changing the
[balance](../reference/go/Door-SetTimeRemaining.md) affects writeback.
The startup deduction only restores minutes withheld at initialization.

The new [runtime allowance](../reference/go/Door-SetDoorTimeLimit.md)
covers the entire session. In `limit`, all five clients replace and clear
the allowance, simulate a five-minute charge against a 20-minute launch
cap, then wait inside the paging prompt. Each sends one warning, exits
with reason 6 and timeout errorlevel 3 and writes 40 of the original 45
minutes to DOOR.SYS. The isolated kernel test advances the clock through
all five deductions. In `hostcut` the shorter DOORDROP budget expires
first, with reason 3 and zero remaining minutes.

The `prompt` scenario checks configurable input against a UTF-8 caller in
each language. The host withholds LF until the door returns from CR,
then supplies a masked CP437 accent, an unmasked four-byte Unicode scalar
with echo disabled, extended keys, an Enter default, a filtered character
and cancellation. The transcript includes the masked erasure and only one
requested newline. The binding tests also alternate legacy and configurable
line readers. Local standard input must use the local CRLF state even if
it arrived through the communications queue.

The `integer` clients reject `0200` for 5 through 20, an overlong line
and trailing junk. After three literal retry messages, editing, an Enter
default and the minimum signed integer all work. The next menu answer
remains in the queue. Each binding also tests a zero default and the
non-retrying invalid-input path.

In `literal` the AVATAR stream selects a temporary attribute and restores
the previous one. In `fallback` the same text reaches a plain caller without
color codes. Both preserve the backticks, percent sign and CP437 accent. Literal printing leaves control characters active. A printable
name and a markup-free print operation solve different problems. Keep opaque
IDs for storage and apply display policy separately.

#### Phase 3 feedback from the Python port

Potshop reports that public APIs replaced all nine workarounds and all
60 application tests passed after migration. Its screen helpers now focus
on the game's appearance. Literal color, answer defaults and echo, pauses,
terminal capabilities, display-safe names, paged selection and shared
argument parsing cover the common interactions. Bounded
[`read_int`](../reference/python/Door-read_int.md) also fixes the price
prompt that previously accepted `0200` as 20.

The largest change was in the tests. [`run_door`](../reference/python/testing.md)
now handles the inherited socket, drop file, child process and transcript.
Potshop can simulate disconnects with the same harness. The report does
not establish that the tests ran on Windows.

The first report identified three follow-ups. Try the new pause options
and [one-page reader](../reference/python/Door-select_page.md) for these cases.

* Let [`pause`](../reference/python/Door-pause.md) use temporary colors so
  Potshop can show its gold prompt and restore the previous attribute.
* Allow [`select`](../reference/python/Door-select.md) to request one page
  at a time. Potshop used to fetch eight rivals per SQLite query. The
  current binding collects all eligible labels before showing the first
  page and accepts at most 65,535 entries.
* Let doors customize the selection prompt text and colors while keeping
  the built-in numbering and navigation.

##### Temporary color and text trials

Potshop compared identical keystrokes on ANSI BBSDEV sessions using the
same binding. The port reported these transcript sizes in bytes.

| Interaction | Original door | Migrated door |
| --- | ---: | ---: |
| Title and quit | 1,645 | 1,932 |
| Play and quit | 3,200 | 3,867 |
| Play, help and quit | 6,324 | 7,380 |

The title used 27 attribute sequences before migration and 58 afterward.
Removing those sequences gave identical bytes. For a batch, also compare
the color of each displayed cell and the attribute left for the next
write. Stripped text alone would miss a color regression.

The shared `batch` trial compares three runs (red, red, green) followed
by an uncolored marker. With the same letters and cell attributes, six
ANSI color commands became three. On plain terminals both paths send
four bytes. Recheck the full screens in Potshop with the same keystrokes.

Potshop found that fitting `Renée` preserved the accent while the
canonically equivalent `Rene\u0301e` became `Renee`. Fitting `李明` produced
an empty label. Python now applies NFC and supports a replacement
character. The game chooses a fallback label. See the
[multiplayer fixtures](../reference/python/testing.md#multiplayer-fixtures)
for two distinct accounts on one node and decoded transcript assertions.

#### Phase 3 feedback from Sherlock

Sherlock reports that all seven original requests have public APIs.
The port adopted independent locks and handle detection. It tried the
door timer, input readers and pager separately and still uses its own
timing and input code in play.

The Go trial covers `dcc9001e982c` on FreeBSD/amd64 with Go 1.26.12.
The game pins that revision and its local workspace points
to the OpenDoors checkout. The port removed four platform files and 82
production lines. It reports identical instruction and menu transcripts
to its 6.4.0 build for local and DOOR32 callers. The migrated game still
uses its own input deadlines and records an unfinished rated case on expiry.

* Independent lock tickets work after disconnect. A stable sibling lock
  file protects the player file across replacement. All nodes must switch
  to the same byte-range locking convention together.
* `IsStreamSocket` replaced two platform probes. Sherlock supplies the
  positional handle as a default in `BeforeInit` so DOOR32 type 2 can
  still select Telnet. An explicit `--socket` selects raw I/O as designed.
* `ConfigEx.RegisterFlags` works, but the game enumerates flag names to
  tell whether a launcher was specified. Review how to expose explicit
  launch choices independently of program defaults. A local BBS caller
  with a drop file still plays a rated game.

##### Initial adoption priorities

The first two changes need testing together. Sherlock currently ends a
read to print its warning. Starting a new read loses the partial line.
The trial should deliver the warning inside the original read, accept
more input and return the complete answer without echoing hidden text.

1. Customize door warning and expiry messages during native operations.
2. Allow permissive CP437 editing while the door timer remains active.
3. Allow pauses without a newline and preserve Telnet CRLF in the pager.
4. Exercise type-2 DOOR32 callers with the shared testing harness.

The port tried a two-second [door allowance](../reference/go/Door-SetDoorTimeLimit.md)
with a five-minute warning. It warned immediately and expired inside the
operator page prompt with `ReasonDoorLimit`, errorlevel 3 and all 45 BBS
minutes intact. Sherlock needs custom warning and expiry text during
blocking calls. The Go time hook cannot safely call door output. Check
that a warning preserves partially edited input, including masking, and
that expiry interrupts paging even when the caller sends no more keys.

Editing, CRLF and silent passwords worked. [`ReadCP437`](../reference/go/Door-ReadCP437.md)
rejected 81 letters at capacity 80. Review an opt-in policy that ignores
excess and unrepresentable characters so Backspace edits the last visible
byte. Keep whole-number validation strict for Potshop. Sherlock also needs
[`Pause`](../reference/go/Door-Pause.md) to leave the cursor on the prompt
line so it can erase the prompt. Review this alongside Potshop's color request.

Sherlock counts the first line after a pause differently. With six rows
and four header lines, the library pauses after lines 2 and 8 and Sherlock
after 2 and 9. The game owns that convention, its TIM schedule's inclusive
closing second and the case menu's editor command. Its case descriptions
also accept an edited, echoed line at a pause, even after the final page.
The game keeps its screen wrapper, CP437 formatting, batched editor
output and post-session logging.

##### Follow-up checks for Sherlock

* Start with 301 seconds and spend three before installing the deadline.
  Warn on the next kernel check. With 300 seconds originally granted,
  Sherlock requests no warning. Check an already elapsed deadline and
  an explicit clear separately.
* Compare the effective budget with the BBS balance, startup cap, runtime
  deadline and host cutoff. Repeat with a shorter host deadline and check
  the exit reason and restored balance.
* Accept Backspace and control bytes on request, ignore extended keys
  and pair CRLF per source. Keep a distinct result for no input.
* End a paged stream after a bare CR and exactly at a page boundary.
  Neither case should add a continuation prompt.
* Distinguish contention from a missing lock directory, denied access and
  unavailable locking. Preserve the operation, filename and OS error.

##### Scripted caller results

Sherlock used Python's [`run_door`](../reference/python/testing.md) to
drive the Go executable with `--node 1` and a BBSDEV caller at security
50 using ANSI and IBM437. The port reported the following results.

| Trial | Rating | Saved state |
| --- | --- | --- |
| Solve case 1 | 1000 | One 174-byte player record, case 1 marked, bulletin updated |
| Disconnect at the first investigation prompt | 0 | One 174-byte player record, case 1 marked, bulletin updated |

Compare the separate Go subprocess tests with the
[DOOR32 harness](../reference/python/testing.md#type-2-door32). Repeat
the launch with the positional `{handle}` argument to pass the actual
inherited socket number. Check for the opening `FF FD 05` in the raw transcript.
An explicit `--socket` would suppress Telnet and invalidate this test.

##### Telnet pager reproduction

A separate Go probe reproduced the reported extra NUL over a type-2
DOOR32 loopback socket. With six rows and four header lines, pass
`"A\r\nB\n"` to [`PageChunk`](../reference/go/Door-PageChunk.md), reset
the line count and pass `"C\r"` and `"\nD\rE\n"` in separate calls.
The first two modes start with `FF FD 05`. The table excludes that negotiation.

| Output mode | A, single CRLF | B, LF | C, split CRLF | CR between D and E |
| --- | --- | --- | --- | --- |
| Telnet NVT | `0D 00 0A` | `0D 0A` | `0D 00 0A` | `0D 00` |
| Telnet with BINARY in both directions | `0D 0A` | `0D 0A` | `0D 0A` | `0D` |
| Explicit raw socket | `0D 0A` | `0D 0A` | `0D 0A` | `0D` |

The table captures the original failure. The pager now sends complete
CRLF pairs together, including across chunks. The NVT encoder adds NUL
only to standalone CR. Use [FinishPage](../reference/go/Door-FinishPage.md)
at EOF to commit a pending CR without another continuation prompt.

### BBSGolf32

Golf's original bundled revision `01809cee` predates `b55b7da`, which shipped in
`v6.4.0`. The upstream queue wait checks shutdown before touching the
queue and after servicing the kernel. The regression tests are
`ODInQueueGetNextEvent` and `ODInQueueEmpty` in `unit/cases/ODInQue`.

The current [launcher](../guides/launcher-options.md#selecting-a-caller-file)
accepts a long explicit BBSDEV.DRP path. In C++, the
[field catalogue](../reference/cpp/fields.md) exposes the source format
through `fields::info_type` and the legacy account number through
`fields::user_num`. A test account of 65553 becomes 17, `RealDeuce` becomes
`Realdeuce`, and `MixedCASE` becomes `Mixedcase`. The resulting
[legacy ID](../reference/api/od_get_user_id.md) is `17:Realdeuce`.
The C++ `name_bytes` member has already undergone that normalization.
The [inspection API](../guides/launcher-options.md#inspecting-a-caller)
retains all three original fields. The `identity`, `bbsdev` and `doordrop`
clients first reject a different required type. The `identity` clients
reject an ambiguous directory and then select the DOOR32 file by format. They inspect the correct
record, remove its source and start the session from the saved data.
The BBSDEV case checks a UTF-8 name longer than 36 bytes and the opaque
key after releasing the original record in C and C++.

The `dorinfo` clients read a mixed-case name from DorInfoA.Def, remove
the file and start on node 10. The `gap` clients verify the saved DOOR.SYS
record and write back to the selected path. The native
`acceptance.dropfiles.inspect-*` cases keep writable primaries present.
The DOOR32 case removes its read-only file before initialization.

A C++ door can release only the default local Up and Down assignments
after personality initialization. A subsequent personality change can
assign them again.

```cpp
using namespace opendoors;
if (d.connection() == connection::local) {
    if (d.get(fields::key_moretime) == (OD_KEY_UP << 8))
        d.set(fields::key_moretime, 0);
    if (d.get(fields::key_lesstime) == (OD_KEY_DOWN << 8))
        d.set(fields::key_lesstime, 0);
}
```

For an already encoded remote frame in a `std::string_view frame`, call
[`d.write_raw(std::as_bytes(std::span(frame)))`](../reference/cpp/door-write_raw.md).
Telnet framing still applies. Raw output bypasses the local display and
virtual screen. A door that also draws through the virtual screen must
account for that divergence. The shared case exercises a raw socket only.

#### Phase 3 feedback from BBSGolf32

Golf's C++ migration uses [`drop_record`](../reference/cpp/drop_record.md)
and [`open_from`](../reference/cpp/door_builder-open_from.md) to keep
original caller names and full account numbers. It uses geometry for
layout and queued input arrival times for the swing meter. The meter
continues animating while an escape sequence is incomplete. Golf uses
[`is_stream_socket`](../reference/cpp/is_stream_socket.md) for inherited
connections and typed fields to release the default aiming keys.
Raw UTF-8 output works remotely. No direct control record access remains.
Golf refreshed its bundled sources, removed the Windows queue patch and
added a CMake option to build against a local OpenDoors checkout.

The port reports 13 installation checks, eight Python integration groups
and four C++ gameplay programs passing on FreeBSD. It also reports 12
simulated rounds with 501 stroke reloads and local terminal checks with
BBSDEV.DRP, DOOR32.SYS, DOOR.SYS and DORINFO. Windows, Linux and PostgreSQL
runtime tests remain unverified. The migration left gameplay, artwork and
saved-game formats unchanged.

Golf ranks the remaining work in this order.

1. Retained Unicode and indexed-color rendering.
2. Standalone local terminal access.
3. Original launch fields and ordered format selection.
4. Native paths and compatibility with existing locks.
5. Physical terminal size independent of reported dimensions.
6. A public C++ helper for encoding a Unicode scalar.

##### Launch inspection

* **Original baud.** The [saved source](../reference/cpp/drop_record.md)
  now exposes DOOR32 line 3. Golf used to reopen the file to require 1 through
  4,000,000 for a Telnet caller. A changed file could make that check
  disagree with the saved record. Expose the original field independently
  of the effective session rate and leave the range to Golf. Test zero,
  4,000,000 and 4,000,001 after removing the source file. Distinguish
  a recorded zero from an absent field.
* **Local display permission.** Golf should be able to reject a local
  BBSDEV caller with `N` on line 19 before starting a session. Preserve
  the distinction between `Y`, `N` and a format without this field. A
  caller with `Y` can still run silently. Neither the effective silent
  flag nor the availability of a console recovers the original answer.
* **Directory selection.** Golf prefers BBSDEV.DRP, then DOOR32.SYS,
  DOOR.SYS and finally a single DORINFO file. It rejects duplicate
  matches at the preferred rank. Try `drop_record::find` with this order.
  Verify that only an absent format advances the search.

##### Paths and locks

The [independent locks](../guides/multinode.md#independent-file-locks)
provide the required ticket lifetime and shared or exclusive access.
Golf reports contention between its Unix locks and OpenDoors on FreeBSD.
Linux interoperability remains unverified.

| Operation | Golf maintenance lock | Original OpenDoors file lock |
| --- | --- | --- |
| Unix lock | `flock` | `fcntl(F_SETLK)` |
| Unix final path component | `O_NOFOLLOW` | Follows symlinks |
| Windows path | Wide characters | C++ accepts ASCII only |
| Windows shared readers | Shared lock on byte zero | Exclusive lock on one of 256 slots |

Use the [native path overload](../reference/cpp/file_lock.md) with
`lock_strategy::native` to match Golf. A Windows reader taking slot one could miss a Golf writer holding
only byte zero. Test both acquisition orders across old and new processes,
including two readers, an exclusive writer and release after a crash.
Check non-ASCII Windows paths and Unix symlink handling separately.
Keep Golf's locking protocol until the replacement passes those checks.

##### Physical size and scalar encoding

* The [session geometry](../reference/cpp/door-geometry.md) removed Golf's
  23-to-25-row correction. Golf still measures the Unix terminal before
  startup because a local BBSDEV record can overstate the available space.
  Try a 132×50 record on an 80×24 terminal. An independent physical query
  should report 80×24, observe a resize and report when no measurement is
  available. Leave the supplied size and page length unchanged.
* Golf's `appendGlyph` encodes individual Unicode scalars. The internal
  C++ `detail::append_utf8` assumes valid input. The public
  [append_utf8](../reference/cpp/append_utf8.md) covers one through four
  bytes and rejects surrogates and values above U+10FFFF.

##### Rendering and standalone terminal trials

Golf retained its renderer and editor during the first migration. Both
[terminal APIs](terminal-services.md) are now available for the next trial. Golf can supply a representative frame and the
sequence of actions from editor startup to game launch. OpenDoors can
use those cases to test two independent capabilities.

* Present the same grid locally and remotely, then change one cell.
  Check indexed color and Unicode output, classic fallback and whether
  presenting the unchanged frame sends any more drawing commands.
* Open a local terminal, cancel editing, restore the console and then
  start a normal caller session in the same process. Check the same
  restoration after a failed terminal setup.

Golf retains its artwork, palette choices, editor commands and record
validation. Each library change we adopt needs a trial in Golf.

## Frame timing

In `frame`, the simulated caller sends Escape and holds the continuation
until the door sends a new frame marker. The clients service the kernel
before consuming Up and a UTF-8 key. They check that at least 30 ms passed
between queue arrival and consumption. The caller also sends another
Escape and waits for a second frame marker after the 250 ms cutoff.
All five clients used to decode the queued suffix as part of Up.
They now check for three distinct characters. The two-slot native UTF-8 test also
polls separately after Escape, left bracket and A, then times out a lone
Escape. Older event reads keep their existing wait semantics.

Golf's follow-up adds three timing checks.

* Move civil time forward and backward in isolated clock tests. Check
  elapsed time, relative waits, inactivity and arrival time against a
  steady reference. Separately exercise an absolute BBS deadline.
* Interrupt UTF-8 decoding with an event that the C++ decoder must replay.
  Verify the original queue time survives replay, including a genuine
  arrival at zero milliseconds.
* Queue Escape at 0 ms, `[` at 400 ms and `A` at 410 ms. Poll at 500 ms
  and expect three events in order. Also queue a timely sequence and
  poll equally late. Expect Up with the final byte's arrival time.

## Requirements and acceptance criteria

See the [roadmap](roadmap-6.5.md) for implementation and verification status.
Keep historical behavior available to existing programs. For each change,
add a failing scenario using the public interfaces before changing the
implementation. Report unsupported platforms and remaining differences
alongside passing tests.

| Need | Observable acceptance criterion |
| --- | --- |
| Runtime door deadline | Install a limit after login with seconds precision. Warn once, expire during native paging, preserve the earlier host cutoff and report a distinct cause. Five minutes spent from a 45-minute balance leave 40 even with a shorter door allowance. |
| Configurable input | Test bare LF, split CRLF per source, extended keys, masked and invisible input including erasure, optional newline, exact CP437 bytes, capacity, cancellation and an absolute deadline. |
| Answers, numbers and pause | Enter chooses a configured default. Echo and newline are independent. Reject the whole invalid number including overflow, allow correction and leave the following prompt intact. Distinguish Enter from any key. |
| Independent locking | Acquire before initialization, after disconnect and from a maintenance process. Verify mutual exclusion, cleanup after crashes, same-process contention and interoperability. Test multiple tickets and shared versus exclusive admission separately. |
| Caller metadata and parsing | Inspect a record without starting a session or adopting a handle. Preserve original names, encoding, format and full identifier. Reject ambiguous or malformed records with field diagnostics. Initialize from that same record without rereading it. |
| Literal display and text fitting | Apply optional colors without interpreting markup, restore prior attributes and fall back on plain terminals. Preserve CP437 accents, remove terminal controls and fit visible cells. |
| Terminal geometry and rendering | Distinguish a supplied 23 rows from an assumed 23, page length and detected size. Compare local and remote frame updates for unchanged cells, Unicode glyphs, indexed colors and classic fallback. |
| Standalone terminal and input timing | Open and close a local editor before launching a door. Restore the console on error. Poll an incomplete escape sequence without blocking, then complete it on a later frame. Measure arrival times separately from consumption. |
| Pagination and selection | Start below a header, feed files or incremental text, honor form feeds, and return control for custom prompts, abort, nonstop, selection and cancellation. |
| Launch and paging helpers | Classify a borrowed device and stream socket without adopting either. Allow application arguments and help without startup. Query overnight paging availability before collecting a reason. |
| Test support | Let an external project run scripted sessions with bounded waits, capture transcripts and simulate a disconnect on Unix and Windows. The in-tree audit uses the public package for the five Hello examples. |

Keep game-specific identity policies, format preference order, accounting,
database locking, scoring, artwork and timing rules in the applications.
