# Go verification record

FreeBSD 15.2 amd64 with Clang 21.1.8 and Go 1.26.12. The current
target is OpenDoors **6.4.0**. The original development checks below
used an unreleased checkout still labeled 6.3.0. Those observations
do not establish compatibility with the published 6.3 SDK.
The first public module version is `github.com/RealDeuce/OpenDoors/v6@v6.4.0`.

## 6.4.0 candidate on 2026-12-23

The [hosted run on `257dd77`](https://github.com/RealDeuce/OpenDoors/actions/runs/51408804300)
passed on Linux and Windows MinGW x64. Linux ran the race detector
in both linkage modes. The macOS job was cancelled before execution.
The optional Windows x86 and FreeBSD jobs were skipped.

On `bdf152b`, macOS 27.3.1 arm64 with Go 1.26.12, Ninja 1.13.2 and
Apple Clang 21 passed `go mod tidy -diff` and both commands below.

```sh
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
python3 -B go/tools/verify.py
python3 -B go/tools/verify.py --rust
```

The archive and vendor test uses `git ls-files`, so use a checkout with
an index. The disposable index matched the commit's tree. Both runs
passed version selection, the eight applicable build tests, vet, package
tests and `cgocheck2` with bundled and installed libraries. The Windows
cross-build case was skipped on this Mac. The first run skipped three
optional interoperability tests. With Rust 1.100.1 available as a test
peer, all 24 example cases passed in each linkage mode, including mixed
Vote sessions and shared and concurrent Ski scores. Go applications do
not require Rust. See the [release record](../release/VERIFICATION.md)
for the separate FreeBSD MinGW cross-link results.

## Reproduce the checks

From the repository root put the selected Go toolchain on PATH. The
standard check uses installed Git, Python 3, CMake, Ninja, pkg-config, a
C compiler and Go 1.26 or newer. It builds a disposable SDK and creates
fresh Go caches under `build/`. Linux also runs the race detector.

```sh
python3 go/tools/verify.py
```

For the full local run use the installed Rust toolchain with its locked
dependencies already cached and the i686 and x86_64 MinGW toolchains
including windres and objdump.

```sh
PATH=/usr/local/go126/bin:$PATH python3 go/tools/verify.py --rust --cross-windows
```

The Rust peers are optional for a Go-only checkout test. All example
runs use the Python clients in the Rust source tree. No Cargo step is
required to build an application. The checks use a local replacement,
a file proxy or file-only Git transport. They have no publish step.

## Extended Go API

The [capability reference](../docs/reference/go/capabilities.md) describes
the options and lifetimes. The public Go `Config` retains its original layout.
The extended entry point is `Config.RunWith`. No public C header or native
library change is required.

| First failing check | Failure before implementation |
| --- | --- |
| `go test -count=1 ./go/opendoors -run '^TestCapabilities$'` | Missing setup, settings, rectangle and window APIs. Further scenarios required the input, editor, session, child and bitmap APIs. |
| `go test ./go/opendoors -run 'TestPersonality\|TestEditorMenu'` | Missing Console, GUI command line and editor menu callback. |
| `go test ./go/opendoors -run 'TestSettings\|TestOperatorHooks'` | Missing hook context and box and exit indices. The record validation test then caught acceptance of an unknown paging policy. |
| `go test -count=1 ./go/opendoors -run '^TestSettings$/^records$'` | The login security level was misnamed as a time value. The test could not compile until the field became `LoginSecurity`. It verifies a login level different from the current level. A second run failed to compile until the auxiliary `USERSXI.BBS` record number and subscription expiration date were named `UserXIRecord` and `SubscriptionExpiryDate`. |
| `go test -count=1 ./go/opendoors/internal/native -run '^TestUniqueControlOffsets$'` | The C macro `user_credit` and `user_net_credit` produced identical offsets. Only `CallerSettings.NetCredit` now writes this value. The records test also checks unsigned values above 2³¹. |
| `go test -count=1 ./go/opendoors -run '^TestLocalEncoding$\|^TestLifecycle$/^flush$'` | Disabling drop files skipped native locale detection. Unix local startup missed UTF-8 in each locale variable and wrote CP437 byte `82` for `é` under `LC_ALL=C.UTF-8`. The flush test now checks the UTF-8 bytes `c3 a9`. |
| `go test -count=1 ./go/opendoors -run '^TestSetup$'` | Missing RunWith and Setup.Validate. The default personality case subsequently required DefaultDraw. |
| `OD_GO_BITMAP_TEST=1 OPENDOORS_LOCAL_DISPLAY=x11 go test -tags opendoors_system ./go/opendoors -run '^TestBitmapWindow$'` | A pixel outside the palette returned ErrNative. The binding now reports ErrInvalidParameter and ignores row padding. |

The targeted tests passed after implementation. The positive bitmap test
requires an SDK built with `OPENDOORS_BUILD_LOCAL_DISPLAY=ON` and a working
display. It passed under Xvfb, including reopening the window, presenting
a subimage, pointer control, timeout and invalid frames. The regular
suites also exercise unavailable displays and callback expiry.

FreeBSD amd64 passed package tests with Go 1.26.12 and 1.27.5, bundled and
shared. Go 1.26.12 passed vet and `GOEXPERIMENT=cgocheck2` in both modes.
The nine build checks passed, including SDK rejection, archive, vendor,
external consumer, native exit and Windows linkage. All 14 scripted
example scenarios passed in each mode with the local C and Rust peers.
The file-only version rehearsal passed. The contract check accounts for
702 entries plus the hotkey callback array. It checks bridge references
and the correspondence between typed settings and C field descriptors.
The count includes C build declarations and platform-specific entries.

MinGW built the Windows x86 and x64 test binaries in both modes. The
extended tests passed under Wine on both architectures, including
startup with a custom default personality and cell readback in the
bundled console callback. Native Windows, Windows GUI interaction, macOS
and Linux were outside the local run. Both strict MkDocs builds passed,
as did the native inventory and strict ownership checks (579/579).

## Earlier 6.4.0 rehearsal with independent tags

The [shared tag checks](../release/VERIFICATION.md#binding-version-alignment-on-2026-12-23)
supersede the version selection results in this section.

- `python3 go/tools/test_build.py Build.test_sdk_rejections Build.test_shared -v`
  rejected the previous 6.3 SDK at the header version guard. The clean
  6.4.0 SDK passed the external build suite, including FreeBSD execution
  against `libODoors.so.6.4` and MinGW x86 and x64 import checks against
  `ODoors64.dll`. Windows evidence remains cross-link only.
- The combined verifier reached `go vet ./...` and failed twice when
  temporary sources in a concurrent build disappeared during traversal.
  `python3 go/tools/test_build.py Build.test_candidate_packages -v` first
  listed the synthetic `build/tmp/generated` package. It passed after
  adding `ignore ./build` to the root module. The rule keeps generated
  build output out of Go package discovery. `go mod tidy -diff` was clean.
  With a fresh 6.4 SDK, the remaining stages passed separately in both
  modes, including vet, package tests, cgo pointer checks, all 14 example
  scenarios, inventory and strict ownership (579/579). The shared consumer
  and archive/vendor tests passed again. Go 1.27.5 also passed both
  package suites and the shared and archive/vendor checks.
- `python3 go/tools/test_versions.py -v` passed for native `v6.4.0`
  and Go `v0.1.0`. A second file-only Git rehearsal put both version
  references on the same commit and produced the same selection.
  The [consumer instructions](RELEASING.md#verify-the-published-release)
  ran against a local file proxy with a fresh cache. The exact module
  and latest both resolved to `v0.1.0`. Both copies of Hello ran.
  No tag was pushed or public discovery requested.
- Release documentation links and shell syntax were checked locally.
  The native tag checker accepted `v6.4.0-rc1` and `v6.4.0`.
  The documentation changes themselves needed no red test.

## Exported API review

The following commands reproduced the failures on FreeBSD before the
corresponding fixes. Both passed afterward with bundled sources and with
`-tags opendoors_system` against the 6.4 SDK.

```sh
go test -count=1 ./go/opendoors -run '^(TestDiagnostic|TestInput|TestLifecycle|TestServices|TestTransport)$/^(lines|scope|flush|error|setup|raw)$'
go test -count=1 ./go/opendoors -run '^(TestDecoder|TestServices|TestInput)$/^(menu|strict|replace)$'
```

The first run returned an empty second line for CRLF, wrote the prompt
after a direct stdout write despite a successful flush, and reported two
session errors after a successful hangup in nested scopes. All three
deadline setters accepted a 90-day wait and replaced expired deadlines.
Log setup and translated native startup errors lost the initialization
category. The second command caught a pending LF check surviving a native
menu or sysop prompt and discarding a later standalone LF.

During concurrent builds, `python3 go/tools/test_examples.py` observed
Ski advancing one frame before the steering input arrived. The collision
fixture now queues the turns at launch and still requires a final score
of zero. All 14 scenarios passed in each mode with the C and Rust peers.

Both modes passed vet, package tests, strict cgo pointer checks and
external consumer and native exit tests. The contract checker, inventory,
strict ownership and both strict MkDocs builds passed. MinGW cross-compiled
the binding tests for x86 and x64 in each mode. Windows execution remains
outstanding.

## Native build and initial session

| First failing command | Failure before implementation | Current evidence |
| --- | --- | --- |
| `python3 go/tools/test_build.py Build.test_bundled Build.test_shared` | Both external consumers failed to read the missing root module. | Both built, ran a local session, polled and returned to the caller. The original system executable loaded the development library labeled 6.3. |
| `python3 go/tools/test_build.py Build.test_manifest` | C wrappers including ODAuto.c were missing. | Go selected the CMake console sources for FreeBSD, Linux, Darwin and Windows, and only the bridge for system mode. |
| `go test ./go/opendoors -run TestLifecycle` | No Go module or lifecycle implementation. | Bundled and `-tags opendoors_system` passed in separate processes for return, application failure, panic and explicit hangup. The tests also cover nil callbacks, consumed claims and expired copies. |
| `python3 go/tools/test_build.py Build.test_sdk_rejections` | The bridge accepted a different ABI generation, a changed field layout and headers missing send or Telnet status declarations. | The build now rejects all four fixtures and missing pkg-config metadata. |

`python3 go/tools/test_build.py Build.test_archive_and_vendor` also ran
the consumer from a local file proxy and a vendored tree. After warming
the cache it verified that edits to OpenDoor.h, ODGen.h and ODCore.c
each force recompilation. It checked the absence of the three complete
source texts in the executable. This reproduces the earlier prototype
as a regression test.

## Windows resources and session failures

- `GO_WINDOWS_SDKS="$PWD/build/go-dev" python3 go/tools/test_build.py Build.test_cross_windows`
  initially found the OpenDoors menu missing from both bundled executables.
  After adding the resource-only objects, both passed. The initial shared
  builds imported the control accessor from the development DLL. The test expects
  matching CMake MinGW installations under `x86_64` and `i686`.
  `python3 go/tools/resources.py --check` reproduced the objects using
  the two installed MinGW windres tools. This is cross-link evidence only.
- `python3 go/tools/test_build.py Build.test_native_exit` ran native callback
  fixtures in separate applications under both linkage modes. A nested
  exit during polling ended the session. A shutdown error joined the
  application error and panic cleanup preserved the original panic.
  Each fixture counted one returning shutdown.
- `go test -v ./go/opendoors` and its shared variant covered fatal startup,
  claims racing across eight goroutines, overlapping entry and diagnostics.
  `GOEXPERIMENT=cgocheck2 go test ./go/opendoors` ran the lifecycle tests.
  On this FreeBSD host `go test -race` reports a sanitizer incompatibility
  with ASLR and PIE before running any tests, despite returning success.
  The race detector still needs a supported runner.

## Configuration and caller records

- `go test ./go/opendoors -run 'TestCP437|TestLaunchFlags|TestValidation'`
  failed on missing codec, flag registration and validation routines.
  The same command passed after implementation, including all 256 byte
  values, replacement and strict policy, flag precedence and field limits.
- `go test go/opendoors/caller_test.go -run TestCaller -v` initially failed
  to compile with missing Program, Node, MaxTime, Inactivity and DropFile.
  A first integration run revealed that V6 treats empty environment variables
  as overrides. The child now removes inherited launcher variables.
  All five scenarios passed, including the DOOR.SYS deduction on rewrite,
  a real rewrite failure joined with an application failure, and unchanged
  DOOR32.SYS and BBSDEV.DRP fixtures.
- All seven build tests passed with the cross SDKs, including rejection
  of the opposite architecture's import library. Both linkage modes passed
  the full Go tests, vet and cgo pointer checks on FreeBSD.

## Display and screen operations

`go test ./go/opendoors -run TestOutput -v` first failed to compile with
missing display, screen, file and writer APIs. The same command passed in
both linkage modes after implementation. A local helper checked individual
cells, colors, scrolling, boxes, cursor positions and screen restoration.
Four loopback cases checked CP437 and UTF-8 bytes, counted NUL, split
line endings and UTF-8, template output, and plain or ANSI file selection.
The seven build tests passed again, including both MinGW architectures.
An external local application built and ran the README example with both
linkage modes. Inventory and strict native ownership passed (579/579).

## Input and Hello

- `go test ./go/opendoors -run TestInput` failed on missing entry points
  including KeyPending and PollEvent. `go test ./go/opendoors -run TestDecoder`
  failed on missing decoder, sample and event types. Both passed with
  bundled and shared builds. The socket fixtures exercise directional
  keys, control bytes, editing, malformed UTF-8, bounded waits, inactivity
  and carrier loss. A decoder test interleaves local and remote samples.
- `python3 go/tools/test_examples.py Examples.test_hello` initially found
  no example, then caught an empty local transcript. The more specific
  `python3 go/tools/test_examples.py Examples.test_piped_prompt` timed out
  before the first key. V6 uses buffered C stdout on pipes. Flushing stdio
  at input and returning shutdown fixed both cases. The two tests passed
  with and without `GO_EXAMPLE_TAGS=opendoors_system`.

## Transport, notifications and services

- `go test ./go/opendoors -run TestTransport` failed on missing raw I/O,
  Telnet status and scoped deferral. Both linkage modes passed after
  implementation, including raw framing, partial sends and stream deadlines.
- `python3 go/tools/test_build.py Build.test_native_exit` failed on missing
  output suppression and then on missing notification and reservation
  methods as those fixtures were added. Both builds now pass the nested
  exit, overflow and cleanup fixtures.
- `go test ./go/opendoors -run 'TestServices|TestReservation'` first failed
  to compile without the new methods. Both modes passed with a temporary
  log, menu, warning delivery, competing child processes, timeout,
  cancellation, callback failure, panic and reacquisition. All seven build
  checks passed again including the two MinGW targets.
- `python3 go/tools/test_examples.py Examples.test_binary` first failed
  because the example directory was missing. Both builds passed the echo,
  oversized length and mid-frame Telnet STATUS change scenarios.

## Shared examples

- `go test ./go/examples/... ./go/opendoors -run 'TestStorage|TestRun|TestScores|TestRecords|TestRecordEncoding'`
  first reported missing storage, course, record and strict encoding routines.
  It passed after implementation, including corrupt files, bounds, collision,
  overflow, padding, name bytes and score ranking.
- `python3 go/tools/test_examples.py Examples.test_ski Examples.test_vote`
  found no non-test sources. The same command passed after adding both
  doors. The full suite ran in both modes with the C example from the
  CMake build and Rust examples built via Cargo offline with the lockfile.
  It checked C, Rust and Go updates on the same Vote files, eight competing
  Go nodes, a failed second-file replacement, and Ski score reloads in both
  directions. All test directories and caller records were disposable.

### Matching the C examples

| First failing check | Failure before the change |
| --- | --- |
| `go test ./go/examples/...` | Ski started in column 20 instead of 17 and ranked older scores first on ties. The new course, date and result graph tests also required missing helpers. |
| `python3 go/tools/test_examples.py Examples.test_hello Examples.test_vote_menu Examples.test_ski` | Hello printed a personalized greeting. Vote lacked the full menu and Ski started a race immediately. All three callers timed out waiting for the C prompts. |
| `python3 go/tools/test_build.py Build.test_external_hello` | The standalone consumer still printed the old greeting. |
| `python3 go/tools/test_examples.py Examples.test_incompatible_scores` | The scoreboard accepted an undated SKI1 file after the shared tests switched to SKI2. |
| `python3 go/tools/test_examples.py Examples.test_unicode_score Examples.test_same_caller` | Ski exited with a text encoding error for a valid UTF-8 name outside CP437. The simultaneous vote check already passed. |
| `python3 go/tools/test_examples.py Examples.test_menu_display Examples.test_unanswered_results` | Vote cleared the screen twice before the built-in menu. |
| `python3 go/tools/test_examples.py Examples.test_c_screens` | The wire comparison found different line endings, banner and prompt colors, and display of the maximum minute count. |

Set `GO_C_VOTE` to the CMake build's `ex_vote` executable alongside
`ex_hello` and `ex_ski`, and `GO_RUST_EXAMPLES` to the directory containing
the matching Rust executables. Run `python3 go/tools/test_examples.py`
with the bundled library, then set `GO_EXAMPLE_TAGS=opendoors_system`
and repeat with the shared SDK. The screen check compares Hello, the Ski
menu, and Vote's menu and cancelled question entry in plain and ANSI mode.
The multi-node tests also exercise simultaneous SKI2 updates and a second
session voting while the first session is waiting for an answer.

## Distribution and review

- `python3 go/tools/check_contract.py` initially found no mapping. A
  comparison against the actual bridge then caught the stdio field
  missing from the Go-specific mapping. The checker covers all 702
  public entries and Rust's extra callback array offset. It checks test
  owners and the set of direct V6 calls and control fields.
- `python3 go/tools/test_versions.py -v` passed against both disposable
  Git history and the file proxy. See [the release rehearsal](RELEASING.md)
  for exact results and the native tag filter.
- The original run passed formatting, both SDK modes, all eight external
  build tests, vet, Go tests and `GOEXPERIMENT=cgocheck2` in each mode,
  all four example doors, native inventory and strict ownership (579/579).
  The C and Rust binaries were rebuilt locally. A further synchronized
  test started both Ski games before letting either write its result.
  Both scores survived in the same file. All 14 example scenarios passed
  on rerun in each mode. Vendoring preserved both Windows resource objects.
  Go 1.27.5 also passed both package suites, version selection, module
  archive and vendor checks.
- The header, documentation and version checks passed with the native
  version unchanged. Strict MkDocs builds passed with both configurations.
  These documentation edits have no runtime behavior requiring a red test.
- Both MinGW targets passed cross-linking and resource checks. Separate
  `go test -c` runs built the test executables for each Windows architecture
  with both linkage choices. These binaries were not executed locally.
- `go test -count=1 -race -json ./go/opendoors -run '^TestEntryGuard$'`
  showed the FreeBSD sanitizer exiting before the first test and a false
  package pass. The verifier's race probe rejects that output and accepts
  the normal test event stream. The later Linux run above passed the
  probe and both race suites.
- The [Go workflow](../.github/workflows/go.yml) defines Linux, macOS and
  Windows x64 jobs with preinstalled tools. Windows x86 and the full
  FreeBSD job require explicit dispatch on trusted builders with the
  indicated labels. See the candidate results above. CI does not release
  artifacts or require Go for native, DOS or Rust workflows.
