# OpenDoors 6.5.0 implementation roadmap

The target is one coordinated release for C, C++, Go, Rust and Python.
Preserve 6.4 APIs and binary layouts. Keep release notes under Unreleased
until version preparation. The [behavior audit](behavior-audit.md) gives
the observable requirements and the limits of current evidence.
[Breaking changes](compatibility-backlog.md) have a separate backlog.

## Phase 1. Review existing behavior

The first pass is complete for the 112 operations in the original
inventory. The [audit](behavior-audit.md#operator-interfaces) distinguishes
92 with shared client observations (including optional X11) from 20
reviewed separately. The POSIX run passed 130 sessions and 24 parser
checks. The X11 run passed another five sessions. Remaining limitations
include target-specific console callbacks, physical serial hardware,
complete flag coverage and asynchronous APIs.

The baseline in `7690bba` compared 60 sessions and 24 invalid command
lines. It left 91 native operations without a shared comparison.
`tests/behavior/scope.tsv` tracks the remaining work by function. For each
area, run representative public consumers against the same fixtures. Record
intentional differences and platform limits. When a discrepancy violates
the contract, retain a failing regression before correcting the implementation.

| Order | Area | Evidence to collect |
| --- | --- | --- |
| 1 | Lifetime, accounting and kernel | Long path readback, carrier and host hangup, servicing, warnings and suppression, active balance and restored minutes |
| 2 | Launch and identity | Native versus portable parsing, quoting, configuration, credentials supplied by the host and original record fields |
| 3 | Input and transport | NUL, extended keys, CP437, UTF-8, line editing, timeouts, typeahead, Telnet, serial and terminal detection |
| 4 | Output and screens | Conversion, markup, control sequences, coordinates, cells, snapshots, windows and local graphics |
| 5 | Services | Reservation waits, menus, paging, logs, chat and child processes |
| 6 | Operator interfaces | Personality availability, built-in actions, callback lifetimes and console helpers |

## Phase 2. Add shared capabilities

Use the [port acceptance criteria](behavior-audit.md#requirements-and-acceptance-criteria)
for the details. Add public consumer tests, native isolated tests where
applicable, examples and documentation with each change. Use the repository
test workflow on each affected platform. Record results and unresolved
differences before marking an item complete.

| Order | Deliverable | Status |
| --- | --- | --- |
| 1 | Runtime deadlines, warnings and independent balance accounting | Verified in `limit` and `hostcut` |
| 2 | Configurable character, line, answer and bounded integer readers | Verified in `prompt` and `integer` |
| 3 | Session-independent reservations, multiple tickets and shared or exclusive access | Verified in `lost` and `acceptance.file_lock` |
| 4 | Standalone drop-file inspection, original caller metadata and initialization from the inspected record | Verified for primary text files in `identity`, `bbsdev`, `doordrop`, `dorinfo` and `gap` |
| 5 | Literal colored output, terminal capabilities and safe display text | Verified in `literal`, `fallback` and `identity` |
| 6 | Terminal geometry with provenance and nonblocking incremental input | Verified in `geometry`, `identity` and `frame` |
| 7 | Composable pagination, prompts, pause and selection | Verified in `choices` and `pager` |
| 8 | Handle classification, paging queries and application argument integration | Verified in `handle`, `chat` and combined help checks |
| 9 | Reusable scripted caller testing tools | Verified with the five Hello examples and [caller tests](../reference/python/testing.md) |

Phase 3 adds [standalone terminal access and retained rendering](terminal-services.md).
Both are available for application trials in all five languages.

## Phase 3. Release criteria

All four ports recommended freezing the API after their SDK 8 trials on
FreeBSD. Review the final SDK 9 changes with the ports, then complete
platform qualification. Keep 6.5.0 under Unreleased.
Plan for fixes only after 6.5 in the 6.x series. Reserve the broader API
redesign for 7.x.

### SDK revision 9

The [SDK 8 trials](behavior-audit.md#trials-of-0be0454) led to the
[final migration checks](../guides/porting-6.5.md#updating-from-sdk-revision-8).
These are binding changes. The native revision marker advances with
the bindings. No native function or public C layout changed.

| Initial failing check against SDK 8 | Finding |
| --- | --- |
| `python3 tests/behavior/check.py --case poll-close` (isolated `exercise` runs of the new case) | C delivered both keys. C++, Go, Rust and Python stopped on a lost carrier while Escape was still pending. |
| `ctest --test-dir CPP_BUILD -R 'native_failure[.]poll_lost' --output-on-failure` | The empty poll raised the disconnected exception before the kernel recorded carrier loss. The manual detection control case already passed. |
| `c++ -std=c++20 -Iinclude -fsyntax-only cpp/tests/input.cpp` | Taking the address of any of the three policy readers was ambiguous. |
| `python3 -m unittest discover -s python/tests -k test_revision_four` (now `test_selection`) | A navigation pair evaluated as false. |
| `c++ -std=c++20 -Iinclude -fsyntax-only cpp/tests/caller.cpp`, `go test ./go/opendoors -run TestSDKGeometry`, `python3 -m unittest discover -s python/tests -k test_selection` | All three reported the old revision. |

### SDK revision 8

Keep the released 6.4.0 interfaces. Consolidate development operations
when the difference is an optional input, extra output or duplicate name.
Retain separate operations where the caller chooses different behavior,
such as detection versus explicit parsing, or polling versus waiting for
a lock. See the [migration table](../guides/porting-6.5.md#updating-from-sdk-revision-7).

The initial checks below used updated tests with the previous implementation
in private builds. Native owner checks used
`python3 unit/tools/run.py --coverage --function NAME --build PRIVATE_BUILD`.

| Initial failing check | What the old implementation did |
| --- | --- |
| [`od_get_launch_info`](../reference/api/od_get_launch_info.md), [`od_inspect_dropfile`](../reference/api/od_inspect_dropfile.md), [`od_read_integer`](../reference/api/od_read_integer.md), [`od_canvas_present`](../reference/api/od_canvas_present.md) | Accepted three, three, five and three arguments respectively. The combined calls require four, nine, six and five. |
| [`od_check_wildcat`](../reference/api/od_check_wildcat.md), [`od_local_stdio_compatible`](../reference/api/od_local_stdio_compatible.md), [`od_get_writeback_info`](../reference/api/od_get_writeback_info.md) | The inspection and accounting mock expectations still depended on the superseded queries. |
| [`od_lock_file`](../reference/api/od_lock_file.md), `ODFileLockWait` | The old lock calls used separate path arguments and a seven-argument wait helper. |
| `c++ -Iinclude -std=c++20 -fsyntax-only cpp/tests/lifecycle.cpp` | The session lacked the combined time budget. |
| `go test ./go/opendoors -run TestSettings` and `-run TestFileLock` | The inspection and positioned presentation calls failed to compile. |
| `cargo test --manifest-path rust/Cargo.toml --offline --locked -p opendoors --test input --test services --no-run` and `--test output --no-run` | Missing pause options and extra lock strategy and canvas arguments. |
| `python3 -m unittest discover -s python/tests -p test_surface.py` | The module exposed the superseded entry points. |
| `python3 rust/tools/test_contract.py Contract.test_sdk8_symbols` | The generated FFI missed the Wildcat preflight or the required budget symbol. |
| `go test ./go/opendoors -run TestRecordEncoding` and `cargo test --manifest-path rust/Cargo.toml --locked --offline -p opendoors --test codec` | Both text fitting functions rejected a third argument. |
| `python3 tools/check_public_contract.py` | The old EOF bit alias remained public after removing it from the reviewed contract. The kernel cases passed before and after the spelling change. |

### SDK revision 7

The [revision 6 trials](behavior-audit.md#trials-of-423ca90) led to a
focused [consumer checklist](../guides/porting-6.5.md#updating-from-sdk-revision-6).
For each native owner below the initial failing command was
`python3 unit/tools/run.py --coverage --function NAME --build PRIVATE_BUILD`.

| Initial failing check | Finding |
| --- | --- |
| `ODLegacySeconds`, `ODLaunchDoor32`, `ODDescribeLegacy` | A tab lost the seconds remainder. Padded negative minutes and tab-prefixed CHAIN balances failed validation. |
| `ODReadWildcat`, `python3 cpp/tests/session.py PRIVATE_CALLER run_from` | Unix concatenated the path and cause. The typed path bypassed validation and exited with status 1. |
| `go test ./go/opendoors -run TestNativeArgumentCompanions` | Both direct and saved launches terminated inside native initialization after `-N 4`. |
| `python3 -m unittest discover -s python/tests -k test_continuations` and `-k explicit_plus_seconds` | A fixture rejected byte 0x1A. A tab-padded CHAIN fixture later failed through both startup paths. |
| `ODLegacyOpen`, `ODHostSame`, `ODCommitReturn`, `ODWriteWildcat`, `ODDropFileClose` | Missing host diagnostics, stale companion checks and lost runtime errors during cleanup. The follow-up read-error case also failed when the runtime left errno zero. |
| [od_exit](../reference/api/od_exit.md), [od_get_writeback_info](../reference/api/od_get_writeback_info.md), `cmake --build PRIVATE_BUILD --target opendoors_acceptance_lifecycle` | Missing result storage and accessor. Subsequent tests distinguished a stale companion from an I/O failure. |
| `c++ -std=c++20 -Iinclude cpp/tests/caller.cpp PRIVATE_LIBRARY -lpthread`, `go test ./go/opendoors -run TestOperatorHooks`, `cargo test --manifest-path rust/Cargo.toml --locked --offline -p opendoors --test policy`, `python3 -m unittest discover -s python/tests -k stale_return_after_disconnect` | Missing binding results and SDK revision. The Python child exited before the disconnect prompt. |

### SDK revision 6

The [revision 5 trials](behavior-audit.md#trials-of-007cbf8) prompted this
pass. Repeat the [trial checklist](../guides/porting-6.5.md#updating-from-sdk-revision-5)
before deciding on stabilization. The table records the original failing
tests. For each native owner, run
`python3 unit/tools/run.py --coverage --function NAME --build PRIVATE_BUILD`.

| First failing check | Finding |
| --- | --- |
| `ODLegacySeconds`, `ODLegacyPort`, `ODLaunchDoor32` | `+309.75` lost its remaining 975 hundredths. A space after port 01 and a balance of -3 minutes were rejected. |
| `ODLaunchLines`, `ODHostMatches`, `ODWildcatLine`, `ODMergeReturn` | A byte 0x1A ended a record before physical EOF. |
| `ODWriteWildcat`, [od_get_writeback_info](../reference/api/od_get_writeback_info.md), [od_exit](../reference/api/od_exit.md) | A missing primary snapshot skipped the failure report. No independent writeback result survived shutdown. |
| `ODExitCompanion`, `ODWildcatPath`, `ODLoadWildcat`, `ODReadWildcat`, [od_check_wildcat](../reference/api/od_check_wildcat.md) | Errors could lose their path or system code during directory cleanup. Independent routing, validation and diagnostics were missing. |
| `go test ./go/opendoors -run 'TestOperatorHooks\|TestCompanionPreflight'` | The status query was absent and validation accepted a conflicting companion. |
| `cargo test --offline --locked --manifest-path rust/Cargo.toml -p opendoors --test policy` and `--test caller companion_preflight` | The writeback query was missing and a malformed companion terminated the process. |
| `python3 -m unittest discover -s python/tests -k stale_return_after_disconnect` and `-k companion_preflight` | The disconnect hid the return outcome. Bad companions exited before the handler ran. |
| `python3 cpp/tests/session.py PRIVATE_CALLER run_from` | Companion failure exited with status 1 before the exception handler ran. |
| `c++ -std=c++20 -Iinclude -fsyntax-only cpp/tests/caller.cpp` and `cmake -S cpp -B PRIVATE_BUILD -DCMAKE_PREFIX_PATH=PRIVATE_PREFIX` | Revision 5 failed the revision 6 assertion. The previous probe accepted an installation with just an outdated `text.hpp`. |

### SDK revision 5

The [revision 4 trials](behavior-audit.md#trials-of-207fc6c) and the
historical review prompted this pass. Repeat the [consumer trials](../guides/porting-6.5.md#updating-from-sdk-revision-4)
before deciding on stabilization. The table records the initial failures.
For a named native owner, run `python3 unit/tools/run.py --coverage --function NAME --build PRIVATE_BUILD`.

| First failing check | Finding |
| --- | --- |
| [`od_exit`](../reference/api/od_exit.md) | A failed DTR operation still incurred the modem wait. Short QBBS returns omitted the hangup byte. |
| `go test ./go/opendoors -run 'TestLaunchPreflight\|TestStandaloneSetup'` | Inspected remote CP437 changed to UTF-8, validation followed the wrong environment handoff and standalone retained a setup socket. |
| `c++ -std=c++20 -Iinclude -Icpp/tests -fsyntax-only cpp/tests/caller.cpp` and `codec.cpp` | Temporary record strings were borrowed. Scalar helpers and revision 5 were absent. A configure probe also accepted a revision 4 `door.hpp` alone. |
| `python -m unittest discover -s python/tests -p test_testing.py` | Missing DOORDROP, continuation and half-close options. The initial fixture also accepted a name line or account outside native limits. |
| [`od_init`](../reference/api/od_init.md), `ODDescribeLegacy`, `ODLaunchDoor32`, `ODApplyDoor32`, `ODInitReadSFDoorsDAT` | DORINFO node suffixes, COM tokens, padded numbers, partial tails, alias-only names, emulation 4 and oversized time values disagreed across startup paths. |
| `ODLegacyOpen`, `ODExitCompanion`, `ODSearchInDir`, `ODInitReadExitInfo` | Selected files lacked validation, Unix case handling missed files and invalid Pascal lengths were accepted. |
| `ODReadWildcat`, `ODWildcatLine`, `ODWildcatCopy`, `ODWriteWildcat` | Incomplete and conflicting overlays applied. The maximum normalized line needed another byte for the terminator. The copy test also failed under AddressSanitizer. |
| `ODDropFileOpen`, `ODDropFileClose`, `ODWriteExitInfoPrimitive` | Opening a return could truncate a live file and the serializer lacked an initial comparison state. |
| `ODHostRead`, `ODHostMatches`, `ODHostSame`, `ODCommitReturn`, `ODMergeReturn`, `ODCheckPrimary`, `ODLegacyPort`, `ODLegacyNumber`, `ODLegacySeconds` and [`od_local_stdio_compatible`](../reference/api/od_local_stdio_compatible.md) | Missing native owners. Follow-up checks caught DOS EOF handling and Unix replacement permissions. |
| `ctest --test-dir BUILD -R 'chain\|wildcat\|sysinfo'` and `ctest --test-dir BUILD -R inspect-chain` | Fractional balances were discarded even on a one-minute edit. |
| `python3 tests/behavior/check.py` and `python -m unittest discover -s python/tests -p test_session.py` | Older fixtures expected a short primary to trigger an overlay, a missing writable primary to be recreated or untouched fields to be reformatted. Updated expectations follow the preservation policy. |

### SDK revision 4

The [four revision 3 trials](behavior-audit.md#trials-of-c6120e2) led to
the following upstream regression tests. Repeat the [consumer checklist](../guides/porting-6.5.md)
before deciding on stabilization. Historical port spelling and other
producer-specific format questions remain part of the separate drop-file review.

| First failing check | Finding |
| --- | --- |
| `go test ./go/opendoors -run TestLegacyLocalIgnoresDropFile` and `-run TestLifecycle/legacy` | Local startup passed the ignored path to native code. A valid file selected account 17 and a missing file exited before cleanup. |
| `go test ./go/opendoors -run TestDirectLocalTelnet` | Local stream validation inspected a discarded default Telnet path. |
| `go test ./go/opendoors -run TestLaunchMode` | The development override lacked a single explicit launcher choice. |
| `python3 unit/tools/run.py --coverage --function NAME` with [`od_get_launch_info`](../reference/api/od_get_launch_info.md) and [`od_get_launch_info`](../reference/api/od_get_launch_info.md) | Empty allocated key storage hid the original number. The optional key flag had no native owner. |
| `python -m unittest discover -s python/tests -p test_session.py -k doordrop_identity` | Direct and saved DOORDROP launches reported an explicit key with neither field or only a number. |
| `ctest --test-dir BUILD -R acceptance.telnet_binary` | A second poll after half-close ended the session before the queued keys at both 38400 and zero baud. |
| `cargo test --manifest-path rust/Cargo.toml --locked --offline -p opendoors --test input socket_half_close` | The new loopback test against the installed revision 3 SDK returned `SessionEnded` during the Telnet command. It also checks raw sockets. |
| Same unit command with `ODComCarrier`, `ODCoreCarrierResult`, [`od_kernel`](../reference/api/od_kernel.md) and `ODInputPending` | Orderly EOF lacked a distinct result, set an error in the public adapter and caused premature shutdown. The shared pending-input check was absent. The existing Unix `ODInputExhausted` tests passed before extracting the shared logic. |
| `cmake --build CPP_BUILD --target caller` and the Python command above with `-k revision_three` (now `revision_four`) | Revision 3 lacked assignable records, getter methods and an independent C++ revision. Python still reported revision 3. |
| `python3 -m unittest discover -s unit/tools -p test_inventory.py` | The scanner expectation omitted the new pending check and earlier input entry points. |

### SDK revision 3

The [trials of 7c4370f](behavior-audit.md#trials-of-7c4370f) prompted
these corrections. Follow the [migration checklist](../guides/porting-6.5.md)
in a fresh build of each door before deciding whether to stabilize.
The following table records failing checks observed before the fixes.
For each native owner listed, run
`python3 unit/tools/run.py --coverage --function NAME` in a private build.
Run Cargo tests from `rust/` and other commands from the project root.

| First failing check | Finding |
| --- | --- |
| `ODLegacyGets`, `ODInitReadSFDoorsDAT`, [`od_init`](../reference/api/od_init.md) and `ctest -R 'dropfiles.*(boundary\|wildcat-extra)'` | A 255-byte argument discarded the last account digit. Account 17 became 1. An overlong line was accepted and a DOOR.SYS continuation disappeared. |
| `ODFindLaunch`, `ctest -R 'dropfiles.door32$'` | The metadata scan skipped an inaccessible preferred symlink and opened the second caller. |
| [`od_inspect_dropfile`](../reference/api/od_inspect_dropfile.md), [`od_inspect_dropfile`](../reference/api/od_inspect_dropfile.md), `cargo test -p opendoors --test caller inspect_before_init` | Missing diagnostic entry point, lost errno and unstructured inspection errors. A vanished selected file also reported a missing match. |
| [`od_read_prompt`](../reference/api/od_read_prompt.md) and `python3 tests/behavior/check.py --case prompt` | Cancelling CR lost the pairing state and a Unicode cancel code narrowed to a byte. |
| `go test ./go/opendoors -run TestExplicitLaunchPriority` | Explicit false selected Sysop. A local override retained the previous file. |
| [`od_init_from`](../reference/api/od_init_from.md), [`od_set_overrides`](../reference/api/od_set_overrides.md), `cargo test -p opendoors --lib launch_tests`, `go test ./go/opendoors -run TestDirectLocalTelnet` | Known local stream conflicts reached startup or passed preflight. |
| `python3 tests/behavior/check.py --case identity --case gap` | An intermediate check rejected a saved record when the same launcher also supplied a path. |
| `ODInputExhausted`, [`od_set_input_pending`](../reference/api/od_set_input_pending.md), `cargo test -p opendoors --test input replay_before_disconnect` | No adapter replay slot. Poll ended a session before returning q after C3 71. |
| `c++ -std=c++20 -Iinclude -Icpp/tests -fsyntax-only cpp/tests/caller.cpp`, `go test ./go/opendoors -run 'TestDetectDropFile\|TestSDKGeometry'` | Mutable caller copies, missing source provenance, revision and geometry checks. |
| `cc -Iinclude -fsyntax-only tests/behavior/testdata/door.c` and equivalent C++20 probe | Positive EOF policy names were unavailable. |
| `python -m unittest python.tests.test_testing.Callers.test_door_sys python.tests.test_session.Sessions.test_revision_three python.tests.test_session.Sessions.test_inspect_dropfile` | Missing DOOR.SYS fixture and SDK constant. A replaced Python record could disagree with its saved account. The revision test also caught an unopened AsyncDoor returning another door’s snapshot. |

Documentation-only changes use the manual and contract checks. Consumer
compatibility, native Windows and physical serial trials remain separate
from host regression coverage.

### SDK revision 2

The [previous trials](behavior-audit.md#trials-of-d01fb00) used
`d01fb004ddbb`. The following changes are under Unreleased in SDK
revision 2. Use the [same checkout for all four doors](../guides/porting-6.5.md)
before deciding whether to stabilize.

| Change | Regression evidence |
| --- | --- |
| Preserve unedited account text across GAP, Wildcat, CHAIN, TriBBS and SFDOORS | `ctest -R 'dropfiles.*(chain|gap|wildcat|sfdoors|tribbs)'` first failed 14 direct and inspected launches. Numbers wrapped at 65536 or lost padding. The exit owner also checks a deliberate change. |
| Rank Unix files before deciding read access | `ctest -R 'dropfiles.*door32'` selected the wrong caller. The `ODFindLaunch` owner first excluded files lacking the owner read bit. |
| Classify padded numeric ports | The `ODDescribeLegacy` owner first classified 01, 001 and 02 as local. |
| Disconnect on Unix stdio EOF when requested | The kernel owner and `python3 tests/behavior/check.py --case local-eof` first lacked the option. The native acceptance case checks queued input and descriptor ownership. |
| Optional cursor placement | The new [cursor owner](../reference/api/od_try_set_cursor.md) first had no definition. The screen acceptance binary failed to link. The Python pseudoterminal case shrinks the window between measurement and placement. |
| Blank DOOR32 fixtures | `python -m unittest python.tests.test_testing.Callers.test_door32_accounts` initially raised ValueError for an empty account. |
| Three Sherlock examples | Run the [launch classification](../reference/go/Door-LaunchInfo.md#example), [deadline comparison](../reference/go/Door-TimeBudget.md#example) and [synchronized disconnect](../reference/python/testing.md#synchronize-a-disconnect) examples. These are documentation changes. |

### Previous trials of 2ae99de

The [previous reports](behavior-audit.md#trials-of-2ae99de) led to six
groups of changes in `d01fb004ddbb`.

1. Legacy fields, historical Wildcat layout, connection writeback,
   signed CHAIN, endpoint encoding and directory errors.
2. Plain clears, local cursor geometry and silent mask semantics.
3. Original account data, launch classification, typed transport and
   explicit local DOOR32 type-1 streams.
4. Sampled time budgets, styled retries, distinct invalid responses and
   C++ guard assignment.
5. Synchronized and paced callers, DOOR32 extensions and a two-node example.
6. Cumulative SDK revision, CMake probes, reference pages and verification.

### Reproducing the failures

Use a private build. The native owner command for each name below is
`python3 unit/tools/run.py --coverage --function NAME`. The installed
Python commands use the private environment containing the extension.

| Red check | Original result |
| --- | --- |
| `ctest -R acceptance.fields`, owners `ODLegacyGets`, [`od_init`](../reference/api/od_init.md), `ODStringToName` | 20 of 40 width cases failed. CRLF shifted fields, names were clipped and blank names could be read before their start. |
| `ctest -R 'wildcat\|chain-negative'`, owners `ODDescribeLegacy`, [`od_init`](../reference/api/od_init.md), [`od_exit`](../reference/api/od_exit.md), `ODReleaseDropPaths` | Six failures exposed shifted alias and connection fields, lost extensions and rejected signed time. The DOS owner also caught a missing connection prefix. |
| `ctest -R dropfiles.*door32`, owners `ODDirOpen`, `ODDirRead`, `ODFindLaunch` | Directory I/O failures appeared as missing files. |
| `python3 tests/behavior/check.py --case identity` | The four bindings disagreed with the native caller on a CP437 placeholder. |
| `python -m unittest python.tests.test_testing.Callers.test_plain_clear_after_color`, owner [`od_clr_scr`](../reference/api/od_clr_scr.md) | The form feed reached the caller but the operation reported an error. |
| `python -m unittest python.tests.test_session.Sessions.test_cursor_resize`, owners [`od_set_cursor`](../reference/api/od_set_cursor.md), `ODScrnSyncLocal` | A cursor in the enlarged 96×30 viewport failed validation. |
| Owners [`od_get_launch_info`](../reference/api/od_get_launch_info.md), [`od_get_dropfile_transport`](../reference/api/od_get_dropfile_transport.md), [`od_get_time_budget`](../reference/api/od_get_time_budget.md), [`od_read_integer`](../reference/api/od_read_integer.md), `ODApplyDoor32`, `ODDropApply`, `ODInitReadSFDoorsDAT`, `ODInitPartTwo` | New definitions, original account storage and type-1 tracking were absent. |
| In `tests/behavior/testdata`, compile `door.cpp` with C++20, `go build door.go` and `rustc --edition=2021` with the local crate for `door.rs`. Try `from opendoors import InvalidInput` and `DropRecord.transport`. | Missing accessors and retry options, deleted optional lock assignment and missing response exception. |
| `python -m unittest discover -s python/tests -p test_testing.py` | Missing Reply and extensions keyword. |
| `cmake -S cpp -B BUILD -DCMAKE_PREFIX_PATH=PREFIX` and the equivalent mixed C/C++ probe | The old header lacks the revision. The old CMake export also caused a C compiler feature error during the C++ link check. |

Masking retains the existing echo-off behavior. The documentation and
regression assertion clarify the contract without changing it.

### Previous trials of 67fda28

The [preceding trials](behavior-audit.md#trials-of-67fda28) used `67fda28`
on FreeBSD.

| Port | Status | Remaining review |
| --- | --- | --- |
| [Iron Ox](behavior-audit.md#phase-3-feedback-from-the-rust-port) | 43 tests passed | Retry CHAIN.TXT after `b26d927`. Retry zero-baud serial callers and blank DOOR32 accounts. |
| [Sherlock](behavior-audit.md#phase-3-feedback-from-sherlock) | No blocker reported | Try CP437 filtering alongside control keys, DEL and deadlines. |
| [Potshop](behavior-audit.md#phase-3-feedback-from-the-python-port) | 63 tests passed, no blocker reported | Repeat lower-bound selection and compare output bytes. |
| [BBSGolf32](behavior-audit.md#phase-3-feedback-from-bbsgolf32) | Gameplay and local handoff passed | Retry DOOR.SYS ordering and editor keys. Check centered frames, Windows fallback and immediate contention. |

### Follow-up to the four trials

These six refinements are implemented under Unreleased. The next step
is for all four maintainers to repeat the [port checks](../guides/porting-6.5.md)
on the same checkout. Remote DEL and strict numeric input retain their
previous behavior.

1. Extend explicit Unix local classification to inherited non-socket
   streams. Preserve descriptor ownership, session identity and writeback.
2. Accept trailing DOOR32 lines and offer an explicit blank-account
   option. Preserve the difference between an absent number and zero.
3. Filter unmappable characters before echo on request, with one deadline.
4. Position a clipped canvas independently on each destination.
5. Report effective color and glyph capabilities before presentation.
6. Make immediate lock contention an ordinary result in the bindings.

#### Follow-up checks

* Unix streams. Running `python3 unit/tools/run.py --coverage --function`
  with [od_init](../reference/api/od_init.md) and `ODInitPartTwo` reproduced node zero becoming one
  and rejection before reservation. Running `ctest -R stdio_eof_serial`
  in the acceptance build reproduced the startup error with a real pipe.
  Both owners and the pipe test passed after the fix. The `local-serial`
  trial uses a pseudoterminal in all five clients. Retry local and
  remote reservation identities and EOF in Iron Ox.
* DOOR32. The same owner command for `ODLaunchDoor32` and
  [od_inspect_dropfile](../reference/api/od_inspect_dropfile.md)
  rejected a twelfth line and the new mode bit. The shared `identity`
  case checks both extension lines and blank accounts. Check that a
  missing account remains distinct from account zero in game records.
* Character filtering. Before the fix, the owner run for
  [od_read_prompt](../reference/api/od_read_prompt.md) returned and
  echoed an unmappable character instead of waiting until the original
  deadline. The `prompt` scenario checks Unicode, CP437, remote DEL and
  Backspace in sequence and compares the exact echo.
* Canvas origins. The `ODCanvasDraw` owner and the `editor` and
  `canvas` public consumers initially failed to compile with offsets.
  Check a move, an unchanged presentation, right-edge clipping and
  fully offscreen placement. Compare Golf's centered 80 by 24 frame
  at both terminal sizes without transmitting a border of blanks.
* Capabilities. The same consumers and the native terminal acceptance
  test lacked a pre-draw query. The `ODCanvasTarget` owner covers both
  Windows paths. Compare the reported mode and actual glyphs and
  attributes on a native Windows console during the next trial.
* Nonblocking locks. The `lost` consumers failed to compile and the
  Python `Sessions.test_file_lock` run raised `AttributeError` before
  the new methods existed. Verify a conflict against the C maintenance
  reader, a successful acquisition and a missing parent directory.
  Existing timeout behavior remains covered.

The binding probes used `c++ -std=c++20 -Iinclude -fsyntax-only`,
`go build` and `rustc --edition=2021` on the respective
`tests/behavior/testdata/door` sources. The new calls initially failed
with missing methods, option fields or arguments. Python rejected the
blank-account keyword and lacked the new character, canvas and lock
interfaces. Run `python3 tests/behavior/check.py` for the end-to-end
checks against a private build of all five clients.

## Phase 3 implementation plan

All eight stages have implementations and local verification for the
[next feedback round](#handoff-for-phase-3). Each stage records the
initial failures and the checks that passed. Target-specific verification
and review of the latest port feedback remain open.

Preserve public layouts, defaults and existing entry points. Prefer
additive accessors and explicit options. Verify shared behavior through
C, C++, Go, Rust and Python wherever applicable. For language conveniences
test the actual consumer idiom. Report remaining differences against
the exact checkout used for the trial.

### 1. Establish the session clock and input timing

* Start with the [three timing regressions](behavior-audit.md#frame-timing).
  Use monotonic elapsed time for arrival stamps, relative waits, inactivity,
  animation and session deadlines. Keep absolute host timestamps and
  schedules on civil time. Test clock corrections without changing the
  machine clock. Document resolution, wrap and fallback on older targets.
* Carry each byte's arrival time through decoding, partial input and
  replay. Zero is valid. Check gaps between queued bytes before accepting
  a continuation. Preserve late bytes for the next read. Verify both
  slow polling and slow typing.

#### Timing verification

Run `python3 unit/tools/run.py --coverage --function NAME` with a
private `--build` directory. The clock mocks first failed in
`ODSessionTimeInitialize` and `ODSessionTimeGet` on civil-time calls.
`ODInQueueAddEvent`, `ODInQueueAddEvents`, `ODInQueueCommitReservedEvent`,
`ODInQueueResetLastActivity` and `ODKrnlTimeUpdate` showed that a clock
correction could also change inactivity. The delayed suffix failed in
`ODGetInputCore` and the new [`od_get_input_time`](../reference/api/od_get_input_time.md) owner initially had no
definition. These and the sequence, buffer and reset tests passed on
FreeBSD, MinGW under Wine and Watcom DOS16 and DOS32 under DOSBox.

In the `frame` scenario of `python3 tests/behavior/check.py`, all five
consumers initially returned Up for the late suffix. All four bindings
then failed the replay timestamp check. The focused run passes in all
five languages. The C++ `native_failure interleaved` test also checks
zero, nonzero and mixed ordinary and incremental reads.

### 2. Make launch inspection and writeback independent

* Round-trip the DoorWay `-1` local marker through inspection and ordinary
  startup. On Unix resolve EXITINFO.BBS's DORINFO1.DEF case-insensitively
  in the same directory. Test missing and ambiguous companions.
* Separate filename detection from reading a named format at any path.
  Retain the existing format filter. Support caller-ordered discovery and
  advance only on a missing match. Return a structured category plus
  diagnostic detail for absence, ambiguity, format mismatch, invalid
  fields and I/O errors. A broken preferred file must stop discovery.
* Offer an immutable view of saved source values. Preserve existing copies
  and use launch overrides for intentional changes. Cover original time,
  ANSI, AVATAR, RIP, connection and locked baud, serial port, security,
  dimensions, BBS name, caller location and BBSDEV display permission
  where present. Distinguish missing fields from false, zero or empty.
  Remove the original file before opening the inspected record to prove
  that validation and startup use the same saved data.
* Allow primary input with Wildcat companion discovery disabled. Separately
  let the application own all exit-file updates. Check byte-identical
  primary and companion files after normal exit, disconnect and expiry
  with writeback off. Verify restored exit state and legacy writeback with
  defaults. Keep freshness, preferred order and baud bounds in the door.

#### Launch verification

`ctest -R acceptance.dropfiles` first reproduced the rejected DoorWay
marker and missing mixed-case EXITINFO companion. The new inspection
calls and source fields first failed to compile. The native tests also
caught differences in legacy graphics parsing. `ctest -R acceptance.stdio_eof`
exposed a second newline after the TriBBS password that shifted the port
and baud fields on writeback. All 33 drop-file and EOF tests pass on
FreeBSD.

With the same isolated command as stage 1, [`od_init`](../reference/api/od_init.md) initially kept
looking for companions, [`od_exit`](../reference/api/od_exit.md) still opened files for writing and
`ODInitPartTwo` cleared RIP and reserved the numbered stream as remote.
All three now pass on FreeBSD, Wine and DOSBox. The five public probes
in `tests/behavior/check.py` initially lacked the new APIs. The inspection
and policy runs passed 58 and 73 checks respectively, including help,
rejection and example cases shared between runs. The policy run covers
the first two startup choices in stage 3 as well.

### 3. Separate session policy, deadlines and BBS accounting

* Allow explicit local classification of an existing Unix stdio caller
  before reservation and EOF policy take effect. Preserve transport,
  numbered node and caller data. Keep the default for zero baud and
  reject incompatible remote transports. Allow suppressing just the
  initial RIP clear while retaining detection and later RIP output.
* Add an absolute session deadline and a separate clear operation.
  A reached deadline expires immediately, including zero. Preserve the
  relative allowance API where zero clears the cap. Compare deadlines
  in the same time domain as input and avoid whole-second conversion
  by the caller.
* Report effective remaining time to the second and the limiting source,
  including an unlimited state. Compare the BBS balance, startup cap,
  runtime deadline and host cutoff. Define ties and rounding. Keep the
  native minute counter, writeback and restored balance independent of
  this query. Verify the earlier host cutoff still wins.
* Support custom warning and expiry messages from the kernel without
  callback reentry. Run [Sherlock's boundary cases](behavior-audit.md#follow-up-checks-for-sherlock)
  and expire inside operator paging. Use stage 4 to check a warning in
  the middle of both visible and masked input.

#### Deadline verification

The stage 1 isolated command first exposed civil-time jumps in
`ODKrnlInitialize`, `ODKrnlTimeUpdate`, `ODSpawnVPEInternal` and
`ODInitPartTwo`. The deadline, message and budget owners initially had
no definition. The relative setter and kernel lacked an absolute mode.
All these cases pass on the four stage 1 targets. The lifecycle build
initially lacked the budget constants and all six lifecycle cases now
pass on FreeBSD. The focused `deadline`, `limit`, `hostcut` and
`readonly-limit` run in `tests/behavior/check.py` passed 53 checks
after adding the missing binding operations. Rust policy and async
tests and Go settings tests also pass.

The isolated [effective time](../reference/api/od_get_time_budget.md)
test also reproduced a distant BBSDEV cutoff wrapping to one second.
The query caps that duration at the largest unsigned 32-bit value.
Watcom's header expands `difftime` as a macro. The generator test
initially missed its explicit mock, so the DOS runs never exercised
the distant date. The generator now installs the mock after the header.

### 4. Finish input and pagination semantics

* Offer opt-in discard of excess or unrepresentable free-form input.
  Backspace edits the last accepted byte. Preserve partial answers
  through warnings without revealing masked or silent input. Keep
  whole-response numeric validation strict, including Potshop's `0200`.
* Let a character read accept controls including Backspace while ignoring
  extended keys. Retain per-source CRLF pairing, cancellation and timeout
  behavior. Keep existing character and pause defaults.
* Fix the [Telnet pager regression](behavior-audit.md#telnet-pager-reproduction).
  Keep complete CRLF together. Give streaming callers an explicit finish
  operation to flush a final CR once, without another prompt. Test every
  split point, empty chunks, form feeds, exact page boundaries and repeat
  finish in raw, NVT and binary modes. Document compatibility for callers
  that currently send a bare CR without finalizing.
* Let a pause omit its newline independently of text, key policy and
  color. Keep Sherlock's header counting and closing-second rules in
  the game.

#### Input and pagination verification

The isolated command in stage 1 initially found missing flags in
[`od_read_prompt`](../reference/api/od_read_prompt.md), [`od_read_integer`](../reference/api/od_read_integer.md) and [`od_pause`](../reference/api/od_pause.md). The pager emitted a
trailing CR immediately and split CRLF across display calls. The finish
owner was missing. All five owners passed on the four stage 1 targets.
The FreeBSD caller passed 58 focused editor checks, 53 pager checks and
53 pause and display checks, each including the common startup probes.
The split-point trials compare raw, NVT and Telnet binary transcripts.
The pause cases check attribute restoration, plain fallback, suppression
of the trailing newline and unchanged default behavior.

### 5. Reduce output overhead and expose invalidation

* Measure [Potshop's color trials](behavior-audit.md#temporary-color-and-text-trials).
  Batch literal runs, avoid redundant attribute changes and restore the
  original attribute on completion or failure. Compare bytes, transitions,
  rendered cells and plain fallback. Verify prompts reach the caller
  before blocking. Keep ordinary writes immediately observable.
* Give pauses temporary colors. Allow configurable choice prompts and
  colors with one page of labels fetched at a time. Test navigation,
  cancellation and stable record indices beyond the current collection
  limit without holding an entire database result in memory.
* Fit canonically equivalent names consistently where normalization is
  available. Document NFC preparation and platform differences. Offer a
  replacement policy for unmappable characters, preserve display bounds
  and leave the fallback name to the application.
* Expose a screen generation counter independently of the canvas. Specify
  which destination changed and how callers establish a new baseline.
  Test chat, warnings, resize, restoration and unsolicited output between
  frames. An unchanged poll must not force a repaint.

#### Display verification

The isolated command from stage 1 initially lacked the batch, UTF-8
label, one-page selection and geometry operations. An empty batch also
changed an unknown attribute. The eight affected local and remote output
owners lacked generation tracking. All 13 owners passed on the four
stage 1 targets. The focused FreeBSD caller runs passed 53 batch checks,
38 identity checks, 43 selection checks and 53 geometry and output checks,
including common probes. Navigation started beyond 65,535 records.
Chat output, a warning during silent input and a screen restore changed
the remote generation. Raw output left the local generation alone.

The Python pseudoterminal trials observed a resize and measured 80×24
with a supplied 120×40 viewport. The independent physical size query
from stage 7 is available now. The caller geometry still reports the
supplied dimensions.

### 6. Integrate locking, launch helpers and feature detection

* Keep portable locking as the default. Add native paths and explicit
  strategy selection. Run the [mixed-process trials](behavior-audit.md#paths-and-locks)
  in both directions. Preserve operation, path and underlying OS errors
  where available, including Go error unwrapping. Keep timeouts distinct
  from failed opens and unsupported locking.
* Expose Go's explicit launcher choices separately from program defaults
  and final overrides. Pair C++ opening from a record with scoped
  `run_from` cleanup. Check simultaneous application and cleanup failures.
  Add a validated public C++ Unicode scalar encoder.
* Provide compile-time feature identification for downstream builds,
  including inspection, incremental input, geometry and file locks.
  Verify a consumer can reject a missing feature at configuration time
  while the shared version remains unchanged.

#### Integration verification

The stage 1 command initially lacked the lock strategy, diagnostics and
new owners. The five common owners passed on all four targets. The
Windows-specific owner passed under Wine. Building the file lock
acceptance target initially lacked the extended entry point. The
FreeBSD and MinGW64/Wine tests now pass with an independent process,
reader coexistence, writer contention and recovery after forced exit.
Unix also exercised a non-UTF-8 name and rejected a symlink. Repeat
on native Windows and Linux before migrating shared data.

The five public probes initially lacked explicit strategy selection.
The focused disconnect run passed 38 checks. Go, Rust and Python lock
tests checked missing parent diagnostics. The Python test also caught a
path object replacing the original string in the exception.

`go test ./go/opendoors -run TestLauncherFlags` initially lacked both
flag queries. The Go tests now distinguish explicit false and zero
values. C++ syntax checks initially lacked the scoped startup, physical
measurement and encoding helpers. All 12 focused CTests passed. Configuring
the C++ consumer against the previous SDK failed at the feature check
and passed with the new headers and library at the same version.

### 7. Share terminal services and retained rendering

* Query physical local dimensions independently of supplied geometry
  and page length. Exercise resize, redirected streams and absence of
  a console without disturbing the remote session.
* Prototype and implement the [terminal design](terminal-services.md)
  using the stage 1 decoder and stage 5 invalidation rules. Present an
  independently owned Unicode grid with classic and indexed colors to
  local and remote destinations. Test changed runs, explicit invalidation,
  clipping, fallback, partial writes and unchanged frames.
* Open an independent local terminal before door startup. Restore console
  state and handle ownership on failure, cancellation and close. Reopen
  and then start a normal caller session. Keep Golf's artwork, palette
  choices, editor commands and record validation in Golf.

#### Terminal verification

The isolated [od_init](../reference/api/od_init.md) test initially entered session setup while an
editor held the console. The stage 1 command also found no owners for
acquisition, cleanup, measurement or input. The affected owners passed
on FreeBSD, MinGW64 under Wine and both DOS targets where applicable.
DOS provides explicit unavailable results. The Rust `--test claim` run
initially lacked a scoped pre-session guard and now passes.

`ctest -R acceptance.terminal` passed on FreeBSD and Wine. The Unix
driver waits for both alternate screen restores before letting the child
exit because FreeBSD can discard unread pseudoterminal output at exit.
The isolated tests inject failure at each acquisition step. All five
FreeBSD consumers decoded a split Up sequence and UTF-8 accent, closed,
reopened, and started a door in the same process. Repeat on native Windows.

The stage 1 command first failed on missing canvas definitions. The
MinGW64 run of `ODCanvasDraw` then lacked a console backend. The 12 new
owners passed on the applicable stage 1 targets. The C++ syntax check,
Go build, Rust metadata build of the public probes and Python
`test_surface.py` initially lacked canvas support. The focused `editor`
and `canvas` run passed 43 checks, including a byte comparison on a
DOOR32 connection. The Unix acceptance test also painted a CP437
operator display and UTF-8 socket caller from the same grid. Repainting
the local display left the caller's frame intact.

Under Wine, `ctest -R acceptance.terminal` read back the literal escape
prefix despite successful VT mode selection. The renderer now probes
an inactive console buffer and falls back to direct Windows cell output.
The same test read back both Unicode characters after the fix.

### 8. Complete caller testing and handoff

The installed `python3 -m unittest test_testing` suite first lacked
`drop_format` and `DoorRun.text`. A directory-only launch then failed
because Unix automatic discovery checks lowercase `door32.sys`.
All nine FreeBSD cases now pass, including raw DO STATUS on launches
with and without a positional handle, decoded text and timeout cleanup.

* Extend the Python harness to launch type-2 DOOR32 records with the
  actual inherited socket available for positional arguments. Assert
  negotiation and preserve raw bytes. Provide decoded transcript text
  with optional ANSI removal and document encoding and Telnet limits.
  Show two players on one node with explicit IDs. Preserve the existing
  BBSDEV default identity and explain its reuse across launches.
* Repeat the [verification commands](#reproducing-the-checks), targeted
  native platform tests, binding suites, ABI checks and strict documentation
  builds. Report which tests ran on real targets, which used emulation
  and what remains unverified. Publish no packages during these trials.
* Update the porting guide with tested examples and a checklist for each
  door. Iron Ox retains DOS byte-range locks, nested servicing, custom
  input and freshness rules. Demonstrate safe servicing from the game's
  retry loop. Leave all four application migrations to their maintainers.
  Keep the release blocked until the ports have tried the agreed changes
  and the results have been reviewed.

## Handoff for phase 3

Use the [porting guide](../guides/porting-6.5.md) to try the same revision
in Iron Ox, Sherlock, Potshop and BBSGolf32. Record the revision, platform,
which workarounds remain and any changed transcripts or file values.
Review outstanding items in the [trial table](#phase-3-release-criteria) before release preparation.

### Checks after d01fb00

The FreeBSD headless audit passed 318 checks, including 285 sessions.
Native CTest passed 171 cases and the installed C++ suite passed 92.
The C++ SDK probe rejected both revision 1 and a revision 2 header paired
with the previous library. The Go tests and vet passed. Python ran 132
tests with three skips and passed strict type checking. The Rust ABI probe
matched 787 layout and constant checks. Rust output, binding, screen,
transport, documentation and contract tests passed.

The isolated owner workflow uses
`python3 unit/tools/run.py --coverage --function NAME`. Selected owners
passed on FreeBSD, MinGW64 under Wine and both Open Watcom DOS targets
under DOSBox. Before the cursor change, generation for the new function
found no definition and `cmake --build BUILD --target opendoors_acceptance_screen`
failed to link. The Windows Rust manual test first expected Unix-only
builder methods. Both MinGW DLLs now export the new cursor operation.
Under Wine, 20 MinGW64 screen, public surface and drop-file checks passed.
Native Windows and Linux, physical serial hardware and network filesystems
remain outside these results. Application trials remain with the maintainers.

### Checks after 2ae99de

The shared audit covered 142 of 162 operations in part. The remaining
20 have separate reviews. The headless audit passed 313 checks, including
280 sessions. With X11 it passed 318, including 285 sessions. FreeBSD
passed 169 native and 92 installed C++ checks. The public ownership check
covered 706 functions. The installed SDK and Rust agreed on 786 layout
and constant checks. Go tests and vet, Rust tests, doctests, formatting,
Clippy, bundled selection, Rustdoc and Python strict typing passed.
The installed Python suite passed 128 tests and skipped three. Both
C++-only and mixed C/C++ probes linked the new SDK. The revision
probe rejected an installation built from `2ae99de`.

MinGW64 under Wine passed 79 selected acceptance tests, including
lifecycle, terminal, exported symbols, field widths and drop files.
A standalone C++ probe checked lock transfer, typed transport and classic
console fallback under Wine. The MinGW32 DLL also cross-compiled.
The affected DOS owners were exercised under DOSBox using Open Watcom.
These checks leave live installations, native Windows, real serial devices
and the four application trials to the maintainers.

### Earlier phase 3 library checks

| Check | FreeBSD result |
| --- | --- |
| Five public clients | 275 headless session scenarios, five more with X11 on Xvfb, and 33 help, parser and example checks in each run. |
| Behavior inventory | 138 of 158 native operations have partial shared evidence. The other 20 have separate reviews. |
| C and installed SDK C++20 | 125/125 and 92/92 CTests passed. |
| Go and Rust | Go packages and examples passed. Rust tests with async and binding features, doctests, bundled checks and Rustdoc comparison passed. |
| Python | 126 tests passed using the locally built extension, including C and Rust interoperability. Strict type checking passed. |
| Native ownership and ABI | 701/701 functions assigned. 768 C and Rust layout and constant checks agreed. |
| Documentation | Public contract and binding checks, regular and offline strict builds. |

For the follow-up, FreeBSD owner runs included strict coverage. MinGW64
under Wine and Open Watcom DOS16 and DOS32 under DOSBox exercised the
affected native owners, including both Windows rendering paths in
isolation. Wine also ran the console and file-lock acceptance tests.
Native Windows, Linux, Turbo C, real serial devices and network filesystems
still need independent confirmation.

The porting examples were checked separately. The Rust retry closure,
Go timer setup and C++ editor and launch excerpts compile. The Python
example passed a signature and normalization check. The shared clients
exercise the underlying APIs against real subprocesses. No application
port or production BBS data was used to run these checks.

The child-process timing regression initially lost its simulated
60-second charge after the clock change. The acceptance fixture now
advances monotonic time and verifies the same minute balance.

### Phase 2 baseline

The final FreeBSD runs exercised 185 headless sessions, 24 invalid
invocations, four application help requests and five independent Hello
examples. All 218 checks passed. The X11 run added five bitmap sessions for
223 passing checks. Of 133 native operations in the expanded inventory, 113
now have some shared evidence. The 20 [separate reviews](behavior-audit.md#operator-interfaces)
still need target-specific coverage.

The local static C build passed 120 CTest cases. The C++20 consumer build
against an installed static SDK passed 90. The Go packages and examples
passed, as did the Rust suite with async and binding features. The C and
Rust ABI check matched 684 layouts, offsets and constants. The Python
suite passed 122 tests against a locally built wheel with the C and Rust
interoperability examples enabled. These are development checks. No
release packages have been published.

Selected isolated owners ran on Unix, MinGW under Wine and Open Watcom
16-bit and 32-bit builds under DOSBox. The Windows handle and lock
acceptance executables also ran under Wine. Native Linux interoperability, native Windows process and
console behavior, the Windows Python harness, Turbo C, physical serial
hardware and network filesystem locking need their own environments.
See the [behavior audit](behavior-audit.md) for scope and limitations.

### Reproducing the checks

Use a private build directory and locally cached dependencies. The two
behavior commands compile clients against the checkout. The second
requires an X11 display and the local display build prerequisites.

```sh
python3 tests/behavior/check.py
python3 tests/behavior/check.py --x11
PYTHONDONTWRITEBYTECODE=1 python3 unit/tools/inventory.py --check
PYTHONDONTWRITEBYTECODE=1 python3 unit/tools/check.py
python3 tools/check_api_docs.py
python3 tools/check_public_contract.py
python3 tools/check_version.py
mkdocs build --strict
mkdocs build --strict -f mkdocs-release.yml --site-dir offline-site
```

### Regression evidence

The individual implementation commits record the failing cases and
commands. Run `python3 unit/tools/run.py --coverage --function NAME` for
each isolated owner with a private `--build` directory. New owners first
failed generation with a missing definition. The following failures
also occurred with implementations present.

| Check | Initial observation |
| --- | --- |
| `python3 tests/behavior/check.py --case telnet` | A resolved remote connection inherited the local UTF-8 preference in the four portable clients. |
| [`od_edit_str`](../reference/api/od_edit_str.md) and the `edit` clients | Deletion exposed a shifted password character. |
| `chat` | C++ lacked a veto hook. Rust and Python reported a graphics error after a successful plain chat. |
| `ODKrnlTimeUpdate` | A hard BBSDEV cutoff could be missed and expired time restored. |
| `identity`, `doordrop`, `dorinfo` and `gap` | Ambiguous directory selection, a missing saved format tag and unsupported legacy records prevented launch. |
| `ODInQueueAlloc` | Enlarging every input slot exceeded the DOS limit. Separate timestamp storage keeps the original slot size. |
| [`od_pause`](../reference/api/od_pause.md) | A missing native press-key message caused a null dereference. |
| `cmake --build` on the C++ test project | The isolated native-failure consumer lacked the new polling symbol. |
| `python3 -m unittest test_testing` in the Python test directory | The external caller module was missing. |
