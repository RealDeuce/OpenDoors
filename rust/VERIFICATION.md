# Rust implementation evidence

## 6.4.0 API review

### Regression tests

Run the native command from the repository root and the Cargo command
from `rust/`. Both failed before the fixes and passed afterward.

```sh
PYTHONDONTWRITEBYTECODE=1 python3 unit/tools/run.py --function ODInitPartTwo
OPENDOORS_LOCAL_DISPLAY=off cargo test --locked --offline -p opendoors --no-fail-fast --test caller --test input --test transport --test services
```

- The native test gave a caller 121 seconds of BBS time with a two-minute
  door limit. Initialization exposed three minutes, retained the deduction
  computed from 32767 and scheduled the first deduction after one second.
  The test now verifies a two-minute balance, one minute withheld and a
  full first minute. Earlier and expired deadlines retain their own timing.
- The Rust BBSDEV case returned `AtMaximum` instead of 120 seconds.
  An external application with a twenty-minute deadline also confirmed
  that a two-minute cap can be read and written back unchanged.
- The second CRLF-terminated line was empty. The socket test covers split
  CRLF, timeouts, empty lines, clearing input and switching to raw input.
  A separate Vote session created a question and recorded the second
  answer using CRLF at every line prompt.
- A shutdown inside an output suppression scope returned two copies of
  `SessionEnded` in `Cleanup`. Both borrowed and owned scopes now skip
  restoration after shutdown. The existing tests still require an error
  when restoration itself ends a live session.
- A missing log directory yielded native error zero. On FreeBSD it now
  produces `Error::Io` with the path and `NotFound`. Windows reports the
  path without treating the Win32 last-error slot as C runtime errno.

An external two-arm match on `Encoding` compiled before the change.
It now fails with E0004 until the consumer allows future encodings.
The V6 shutdown hook cannot identify expiry, so the existing
`TimeExpired` variant remains reserved. This clarification changes no
runtime behavior. Doctests passed before and after editing the examples.
Compiling the README, crate documentation and guide snippets separately
and invoking each with `--help` reproduced exit 1 with `HelpRequested`.
All three now print usage and exit 0, and each passed `--local --silent`.

### Local verification

The working-tree selector identified `ODInitPartTwo` alone. Both FreeBSD
configurations passed with `--coverage`. The same owner passed on MinGW
x86 and x64 under Wine, Watcom 16-bit and both 32-bit calling conventions
under DOSBox, and Turbo C 2.01. The inventory check and strict ownership
check passed for 579 functions. All 66 native CTest cases passed with
warnings as errors. Both strict documentation builds passed, along with
the version, API documentation and public contract checks.

The Python extension built offline against the updated Rust code using
the cached directory source documented in `python/VERIFICATION.md`.
All 27 session tests passed in an isolated environment. Direct checks
confirmed the two-minute limit and a path-bearing `FileNotFoundError`.

The offline `python3 rust/tools/verify.py --bindings all --extended`
run passed on FreeBSD with Rust 1.100.1. The default Clang and libclang
selection initially failed on the Windows intrinsic headers. Setting
`CLANG_PATH=/usr/local/llvm21/bin/clang` and
`LIBCLANG_PATH=/usr/local/llvm21/lib` as in the workspace README made
Unix and both Windows generations match the checked-in bindings.

Fresh Git and archive consumers built and ran from a new directory.
All ten SDK discovery tests passed. Installed shared, installed static and
bundled builds each passed 594 ABI comparisons, the Rust tests and
doctests, strict Clippy and all seven example checks including C Vote
interoperability and eight concurrent voters. Rustdoc passed with warnings
denied. This is local working-tree evidence. Hosted Rust jobs and
installation from the live registry remain unverified for these changes.

## First hosted run and follow-up

On `fffd083`, the [Rust workflow](https://github.com/RealDeuce/OpenDoors/actions/runs/50899098373)
passed on Ubuntu. Both MSVC targets matched all 596 ABI comparisons before
the external shared consumer failed to link the direct `od_control` reference.
The Windows declaration needs DLL import indirection for shared SDK builds.
The native DLL already exports the data. The macOS runner also encountered
a failed copy of `door.cfg` while several C examples linked in parallel.

- `python3 rust/tools/test_contract.py Contract.test_windows_control_import`
  failed on the missing Windows data import attribute. The regenerated
  declaration and SDK link check now use the same shared-only selection.
  The existing raw consumer still compares the address with the getter.
- `python3 rust/tools/test_package.py Contents.test_verifier_checks_both_distributions`
  failed because the simulated macOS SDK build used four parallel jobs.
  The Rust verifier now serializes that build on macOS. Native project
  build files and the default Cargo build are unchanged.
- Both tests passed after the changes. Small Rust object probes targeting
  MSVC x86 and x64 produced the respective imports `__imp__od_control` and
  `__imp_od_control`, retaining direct references for static linkage.
  Linking the probes with the existing MinGW import libraries resolved
  both to `od_control` in `ODOORS63.dll`. Hosted MSVC runs exercise the
  complete Windows Rust consumer.

On `14539e7`, both Windows DLL consumers linked and passed. The macOS
example build completed. Later checks found two more issues.

- The MSVC `cargo clippy --workspace --offline --locked --all-targets -- -D warnings`
  run rejected two implicit references to packed callback fields in
  `tests/services.rs` with E0793. Compiling those assertions against a
  packed control structure reproduced the error locally. Copying both
  callbacks into locals before checking them passed the same compile test.
- On macOS `Discovery.test_stale_archive` accepted an empty archive beside
  a working dylib. On FreeBSD, running
  `OPENDOORS_PREFIX="$PWD/build/rust-push/sdk" python3 rust/tools/test_sdk.py Discovery.test_stale_archive`
  with a second valid SDK on the test's search path reproduced the false
  success. The Unix static probe now passes the selected archive by absolute
  path. The same test rejected the damaged SDK after the change.

## Integration with the pushed C changes

The Rust workspace was checked against native commit `3c96dd8`, including
the Telnet STATUS, port cleanup and final log entry changes. On FreeBSD
all 66 native CTest tests passed. Both installed SDKs passed 28 acceptance
tests each and exported all 89 expected Unix symbols. This includes the
new Telnet BINARY and drop-file acceptance coverage.

The selector comparison from `661dcf6` through `3c96dd8` covered the 18
functions with changed unit cases. Their Unix tests passed with
`--coverage`. The Rust-only change selects no additional native owners.
Inventory, strict ownership, contract, version and both strict documentation
builds passed. The test-first records below cover the implementation.

## Transport and same-version SDK checks

This follow-up uses the working tree with the native Telnet STATUS changes
and both new accessors. Build the SDK and stage the crates together from
that revision. The earlier candidate and counts below predate this work.
The normal Cargo default remains the bundled static console library.

### Test-first record

Run from the repository root unless indicated. Each red case passed after
implementation. The native cases were rerun with `--coverage`.

| Red command | Observed failure |
| --- | --- |
| `python3 unit/tools/run.py --function od_set_telnet_binary_fallback` | The generator found zero active definitions. |
| `python3 unit/tools/run.py --function od_get_telnet_binary` | The generator found zero active definitions. |
| `python3 unit/tools/run.py --function ODComGetByte` | The STATUS test could not compile because the reported state was missing. |
| `python3 rust/tools/test_contract.py` and `python3 rust/tools/bindings.py --check` | The native contract had two functions missing from the target bindings and Rust mapping. |
| `OPENDOORS_PREFIX="$PWD/build/rust-transport/sdk" python3 rust/tools/test_sdk.py Discovery.test_stale_header Discovery.test_stale_archive` | Cargo accepted both a header with missing declarations and a static archive with no symbols. |
| In `rust/`, `cargo test --locked --offline -p opendoors --test transport` | The Telnet types, raw input methods and scoped output deferral were absent. |
| `python3 rust/tools/test_examples.py Examples.test_binary` and `python3 rust/tools/test_package.py Contents.test_crates` | The binary example executable and package source were missing. |
| `python3 rust/tools/test_examples.py Examples.test_binary` with an updated peer script | The door exited successfully after a STATUS report withdrew both assumed directions. It now checks after reads and before echo attempts. |
| `python3 tools/check_api_docs.py` | The accessor pages and a link to the raw input constant were missing. |

### Local results

- On FreeBSD x86-64 with Rust 1.100.1,
  `python3 rust/tools/verify.py --bindings all --extended` passed.
  Bundled, installed shared and installed static builds each passed 594
  layout and constant comparisons, symbol checks, Rust tests, Clippy,
  rustdoc and seven example controller tests. All ten SDK discovery
  tests passed. A separate check paired current headers with real older
  6.3.0 shared and static binaries. Both target link probes diagnosed
  the two missing Telnet symbols without running a target executable.
- Reran the transport tests in all three modes with extra decoder replay
  and clear-input checks. The seven child scenarios cover byte preservation,
  deadlines, mixed input, nested deferral, unwinding, shutdown on restore,
  deferred inactivity warnings, four fallback modes, a peer override and
  exact retry of a partially accepted IAC stream. Formatting, Clippy and
  an offline `DOCS_RS=1` documentation build with warnings denied passed.
- `python3 rust/tools/test_consumer.py` passed again with the final example.
  The offline package test verified 94 sys files and 44 safe files, including
  the transport module and binary example. Both packaged and local Git
  applications built and ran after moving the executable.
- All 64 native CTest tests passed, including the Telnet socket test.
  Separate installed shared and static suites passed 26/26 each. Both
  libraries exported all 89 expected Unix symbols. Unix coverage runs
  also passed for the socket sender, kernel, unsolicited output control,
  time updates, pending dispatch and time-message delivery.
- The working-tree selector identified affected native owners. Targeted
  MinGW x86 and x64 tests under Wine passed for the accessors, byte reader
  and socket sender. Both cross-built DLL export tables contain the new
  functions. The byte reader passed DOSBox tests with Turbo C 2.01 and
  Open Watcom 16-bit and both 32-bit calling conventions.
- `PYTHONDONTWRITEBYTECODE=1 python3 unit/tools/inventory.py --check` and
  `PYTHONDONTWRITEBYTECODE=1 python3 unit/tools/check.py` passed with
  579/579 owners. API documentation, 702-item public contract, version,
  both strict MkDocs builds, offline font check and `git diff --check` passed.
- Native C compiler warnings about existing unused code and partial
  initializers remain. Hosted CI, Rust execution outside FreeBSD, hosted
  docs.rs, live registry checks and publication were not performed.

## Cargo distribution follow-up

These results supersede the original SDK-only packaging counts below.
All local crates and third-party build dependencies came from the
checkout or the existing Cargo cache. Tests use Rust 1.100.1 on FreeBSD
x86-64. The initial supported compiler series is 1.100. Older compilers
and the 1.100.0 patch level were unavailable for comparison.

### Test-first record

Commands run from the repository root unless indicated. Each targeted
test passed after the relevant change.

| Red command | Failure before implementation |
| --- | --- |
| `python3 rust/tools/test_bundled.py` | No bundled source list. With SDK discovery disabled, the portable consumer failed looking for opendoors-shared via pkg-config. |
| `python3 rust/tools/test_bundled.py Bundled.test_metadata` | Both crates lacked the default bundled feature and release metadata. |
| `python3 rust/tools/test_stage.py` | There was no staging tool to assemble a self-contained workspace. |
| `python3 rust/tools/test_package.py Contents.test_verifier_checks_both_distributions` | The verifier skipped staging and consumer tests and exercised only installed libraries. |
| `python3 rust/tools/test_bundled.py Bundled.test_ci` | Fresh CI jobs had no step to populate the locked dependency cache. |
| In `rust/`, `cargo test --offline --locked -p opendoors --test output` | A newer DOOR32 session sent IAC DO STATUS before the NVT payload. The wire assertion treated the negotiation as data. |

The Telnet case failed in both the installed and bundled runs. The C
socket test and handle initialization code confirmed the exact three-byte
request. The Rust fixture now removes the binary-mode override, recognizes
only that optional prefix and compares the entire framed payload. It also
passed with the earlier static SDK that sends no request. The native
protocol implementation is separate work.

### Consumer verification

- `python3 rust/tools/test_consumer.py` passed for the packaged and Git
  cases. The package test staged the native source, verified the two
  archives with Cargo, and set up an isolated Cargo home using a local
  directory source for all packages. A new application ran `cargo add
  opendoors`, built with its lockfile, and ran after moving its executable.
  Adding the raw crate with its own defaults disabled exercised Cargo
  feature unification and the raw session test. The Git test used only a
  disposable file URL and the cached dependencies. Neither used a live
  registry, preinstalled OpenDoors SDK or loader override.
- A separate `cargo add --offline --path` application using the exact
  program from the Rust guide printed the local greeting, read a key
  and exited successfully. FreeBSD `ldd` showed no OpenDoors shared library.
- The staging test compared two independent trees byte for byte.
  `cargo package --workspace --locked --offline` produced a 94-file sys
  archive and a 41-file safe archive. The sys archive includes the
  Windows resources and Trio permission notice. The library source tree
  contains no second maintained copy of the C implementation.
- The actual Cargo build script ran with both MinGW target environments.
  Both static archives included ODRes.o with a resource section, and
  the matching MinGW compilers linked the C logging acceptance program.
  This checks cross-compilation and linking only.
- `cargo publish --dry-run --offline --workspace --locked` requested
  registry access and stopped. Use [the release checklist](RELEASING.md)
  for online dry runs, ownership checks and the live smoke test.
  Hosted CI, native Rust runs outside FreeBSD, docs.rs execution and
  publication remain pending. No secrets were needed.

### Final checks for the distribution follow-up

- `python3 rust/tools/verify.py --bindings all --extended` passed on
  FreeBSD. Bundled, installed shared and installed static modes each
  matched 594 ABI comparisons and passed Clippy, Rust tests, examples
  and all six example controller checks. The native compiler reported
  existing unused code and partial initializer warnings. All eight SDK
  discovery tests passed.
- A separate candidate prepared from 661dcf6 with the Rust work and
  two native shutdown fixes passed offline package verification, direct
  `cargo add opendoors-sys` and `cargo add opendoors` using a local
  source, and `DOCS_RS=1 RUSTDOCFLAGS="-D warnings" cargo doc --workspace
  --no-deps --offline --locked` on FreeBSD.
- `python3 unit/tools/inventory.py --check` and `python3 unit/tools/check.py`
  passed with 577/577 owners in the working tree and 574/574 in the
  separate candidate. This follow-up changed no native functions.
  Both strict MkDocs builds passed, as did the public contract and
  version checks. The API documentation checker passed for the candidate.
  In the working tree it flagged a separate unlinked GETIN_RAW reference
  in the Telnet guide.

## Milestones 1 and 2, raw bindings and session lifecycle

FreeBSD x86-64, Rust 1.100.1, OpenDoors 6.3.0. The SDK came from this
checkout with the optional local display off. All commands used installed
tools and offline Cargo. The Rust commands below run in `rust/` with
`OPENDOORS_PREFIX` and the loader path set as in [the build guide](README.md).
Python commands run from the repository root.

### Red tests observed before the corresponding change

| Command | Observed failure |
| --- | --- |
| `cargo test --offline -p opendoors-sys --test local` | The new crate lacked the native control object, constants and functions (E0425). |
| `python3 rust/tools/test_sdk.py` | Cargo accepted a changed ABI, missing library, invalid prefix and invalid link mode. |
| `python3 rust/tools/test_sdk.py Discovery.test_mixed_sdk Discovery.test_wrong_architecture` | Cargo accepted a header from a different prefix and a conflicting SDK pointer width. |
| `python3 rust/tools/test_contract.py` | The reviewed declaration disposition table was missing. |
| `cargo test --offline -p opendoors-sys --test claim` | The dependency graph had no shared initialization claim (E0425). |
| `cargo test --offline -p opendoors --test errors` | The wrapper lacked its error type (E0432). |
| `cargo test --offline -p opendoors --test lifecycle` | Initially the session API was absent (E0432). After adding defaults tests, local sessions reported ANSI off and zero minutes because disabling drop files skips the native forced-local defaults. Adding cooperative shutdown scenarios then exposed the missing poll method (E0599). |
| `RUST_DOOR_SCENARIO=fatal OPENDOORS_LOCAL_DISPLAY=off BBSDEV_DRP=relative cargo test --offline -p opendoors --test lifecycle -- --exact child --nocapture` | A fatal V6 startup error exited with status zero. The parent now requires status 1 and the drop-file diagnostic. |

The ABI test initially found a mismatch at the physical credit field. The C
compatibility macro selects a different field. The test checks that alias and
then measures both actual offsets. During the input shutdown test the native
wait had already set ERR_GENERALFAILURE before the next Rust call. The test
captures that diagnostic on return and checks that subsequent Rust operations
leave it intact. The explicit shutdown tests still require a clear error field.

### Results

- The targeted Rust, SDK and contract tests above pass after implementation.
  Fatal paths are checked from a parent process. One session per child covers
  normal return, explicit hangup, dropped and forgotten owners, early errors,
  panic unwinding, recursive initialization, eight racing builders, startup
  failure, native parser failure, local defaults, kernel exit and exit during
  native input. Three compile-fail cases cover movement, sharing and reuse.
- `python3 rust/tools/verify.py --bindings all` passed with matching LLVM 21
  libclang and Clang, bindgen 0.73.2 and both MinGW cross compilers. It built
  all six existing C examples. Each link mode passed a separate external
  consumer, 594 C/Rust layout and constant comparisons, signature checks,
  symbol linkage, a real variadic call and a shutdown callback. Cargo tests,
  formatting, strict Clippy and rustdoc passed.
- Both MinGW compilers accepted the generated C signature probe for x86 and
  x64. This only checks C compilation. Rust execution on Windows, Linux and
  macOS and the hosted CI matrix remain outstanding.
- `PYTHONDONTWRITEBYTECODE=1 python3 unit/tools/inventory.py --check` and
  `PYTHONDONTWRITEBYTECODE=1 python3 unit/tools/check.py` passed with 573/573
  existing native owners. Those initial milestones changed no native sources or headers.

## Milestones 3 and 4, caller data, output and screen

### Red tests observed before the corresponding change

| Command | Observed failure |
| --- | --- |
| `OPENDOORS_LOCAL_DISPLAY=off cargo test -p opendoors --test config --offline` | Missing encoding, inactivity and time types and argument parsing (E0432, E0599). |
| `cargo test --offline -p opendoors --test caller` | Missing caller configuration and node selection (E0432, E0599). After implementation the local BBSDEV child crashed in ODComClose during shutdown. |
| `PYTHONDONTWRITEBYTECODE=1 python3 unit/tools/run.py --function od_exit` | Both native configurations tried to operate on a null port with a restored nonzero baud rate and missed cleanup of a real port when the restored baud rate was zero. |
| `cargo test --offline -p opendoors --test output` | Missing Color, Rect, Destination and display methods (E0432, E0599). |

### Results

- The targeted Rust tests passed. Caller records use disposable files only.
  GAP rewrites restore the cap deduction. DOOR32 and BBSDEV files stay
  unchanged. A directory replacing DOOR.SYS caused a real rewrite failure
  with and without a simultaneous application error.
- The native fix guards line control with the live port handle and releases
  allocated ports independently of the restored file rate. No public
  declarations changed. Rebuild the SDK from this checkout for local
  BBSDEV sessions. The older library can crash before returning to Rust.
- The targeted od_exit test passed on FreeBSD in release and diagnostics,
  with native coverage, and under Wine on x86 and x64 MinGW. DOSBox passed
  watcom16, watcom32r, watcom32s and Turbo C 2.01. The working tree selector
  identified od_exit as the only affected native owner.
- Local and virtual screen tests checked literal formatting, CP437, color,
  position, clearing, scrolling, boxes and snapshot restoration, including
  rejection after a dimension change. Loopback tests captured CP437, UTF-8,
  raw NUL, Telnet escapes, extension selection and a 16 MiB partial write
  followed by an exact retry.

## Milestones 5 and 6, input, notifications and shared resources

### Red tests observed before the corresponding change

| Command | Observed failure |
| --- | --- |
| `cargo test --offline -p opendoors --test input --test lifecycle` | No Connection, InputSource, Key or safe timed read (E0432, E0599). After implementing reads, the Unix local input child hung until its watchdog fired. Forced local mode now preserves the V6 stdio fallback rate. |
| `cargo test --offline -p opendoors --lib` | Missing incremental decoder and deadline arithmetic (E0425). |
| `cargo test --offline -p opendoors --test services` | Missing notifications, log, menu and reservation APIs (E0432, E0599). With those implemented, shutdown after native logging reported ERR_GENERALFAILURE. |
| `python3 unit/tools/run.py --function ODLogClose` | The new final-record case failed when public writes were unavailable during finalization. |
| `python3 unit/tools/run.py --function ODLogWriteEntry` | No private writer existed. |
| `python3 unit/tools/run.py --function od_log_write` | Lazy-open and failed-write cases missed the private writer and lost the expected failure diagnostic. |
| `cc tests/acceptance/logging_test.c -I"$OPENDOORS_PREFIX/include" -I"$OPENDOORS_PREFIX/include/opendoors" -L"$OPENDOORS_PREFIX/lib" -lODoors -o build/rust-goal/work/logging` followed by `(cd build/rust-goal/work && OPENDOORS_LOCAL_DISPLAY=off ./logging)` | The returning exit left a nonzero error and omitted the final record on a writable stream. |

### Results

- Input, lifecycle and decoder tests passed, including source separation,
  real stdio, split characters across timeouts, invalid UTF-8 recovery,
  function and cursor keys, line limits, a disconnect during a wait and a
  nested returning exit in the safe timed reader.
- Services tests passed with an inactivity callback during a wait, nested
  shutdown, one disconnect notification, queue overflow, menu fallback,
  paging cancellation and a flushed log. Two loopback nodes contended for
  VoteUsers while VoteQuestions remained available. The first test setup
  used two local sessions, which share a single Local registry identity.
  Distinct DOOR32 node identities exercise actual ticket contention.
  Tests cover zero and finite waits, cancellation, reacquisition, release
  on unwinding and combined application and release errors.
- The native logger now appends through a private helper while finalizing,
  leaving the public lifecycle guard in place. The rebuilt SDK passed
  the C acceptance case including the text of the final record. All three
  changed logger owners passed individual native runs with `--coverage`.
  The selector includes all eight ODLog owners and od_exit. Inventory was
  regenerated for the added helper and shifted source lines.
- The native defects are tracked in [issue 13](https://github.com/RealDeuce/OpenDoors/issues/13)
  and [issue 14](https://github.com/RealDeuce/OpenDoors/issues/14).

## Milestones 7 and 8, examples and packaging

### Red tests observed before the corresponding change

| Command | Observed failure |
| --- | --- |
| `cargo test --offline -p opendoors --test caller --test codec` | No exact caller bytes or record codecs (E0599). |
| `cargo test --offline -p opendoors --example vote --example ski` | The new example tests lacked Vote records, the Ski simulation and the score codec (E0425, E0433). |
| `python3 rust/tools/test_examples.py` | The child controller could not launch Hello, Vote or Ski. |
| `python3 rust/tools/test_package.py` | Both package listings lacked LICENSE and README.md. The portable consumer test was missing. |
| `python3 rust/tools/test_sdk.py Discovery.test_mixed_patch_versions Discovery.test_wrong_architecture` | Cargo accepted conflicting patch versions between the header and package metadata. |
| `cargo test --offline -p opendoors --test input` and `cargo test --offline -p opendoors --test output` | A remote-only raw write reached local Unix stdio and a remote-only display silently succeeded without a remote endpoint. |
| `python3 rust/tools/test_contract.py` | The mapping omitted three live V6 control fields and listed three unused fields as safe. |
| `python3 rust/tools/test_package.py Contents.test_offline_display_configuration` | The optional display configuration inherited the dependency manager's default download setting. |
| `cargo test --offline -p opendoors --test errors` | The error message incorrectly described a failed reservation release as shutdown. |

### Results and scope

- The targeted commands passed after implementation. The ABI and safe
  contract checks build in a separate Cargo project. A test initially
  assumed that a socket write was immediately queued. The fixture now
  waits for positive queue status before asserting poll and discard
  behavior. Five consecutive input test runs passed.
- `python3 rust/tools/verify.py --bindings all --extended` passed on
  x86_64-unknown-freebsd with Rust 1.100.1 and Clang 21.1.8. This checks
  binding regeneration, SDK rejection, 594 ABI comparisons per link mode,
  function signatures and links, safe and raw consumers, source formatting,
  strict Clippy, unit and integration tests, compile-fail cases, examples,
  strict rustdoc and offline packaging. The optional display was off.
- `python3 rust/tools/verify.py --local-display --extended` also passed
  with the optional display built using installed dependencies. The
  session fixtures still use headless mode.
- In both link modes the example controller greeted a local and socket
  caller, exercised timed Ski steering and score reload with and without
  ANSI, tested truncation and a failed Vote file replacement, and verified
  all eight concurrent increments. C Vote read a Rust question and recorded
  an answer. Rust rejected a repeat by that exact name, read the C total
  and cast another vote. C then displayed the updated total. No live BBS
  files were used.
- Both crate archives built and verified with offline Cargo. In the Git
  checkout the sys archive had 12 files and the safe crate 42, including license notices, examples
  and tests. The repository's six native example binaries and both runtime
  data files were checked in the native build before testing Rust.
- Standalone CMake builds of `tests/acceptance` using the installed SDK
  passed 26/26 tests for Shared and 26/26 for Static. An earlier run
  forced `OPENDOORS_LOCAL_DISPLAY=off` into the C lifecycle and screen
  tests, overriding their required presentation setup. Both passed with
  their normal environment. The Rust headless setting is confined to its
  own child processes.
- Native selection used `python3 unit/tools/selector.py --working-tree`.
  The nine selected ODLog and ODInEx2 functions passed FreeBSD coverage,
  x86 and x64 MinGW under Wine, watcom16, watcom32r, watcom32s and Turbo C
  2.01 under DOSBox. No coverage waiver was added. Inventory and strict
  checks passed with 574/574 owners at this revision.
- API docs, the 700-item public contract, version consistency and both
  strict MkDocs builds passed. The offline output had no Google font URLs.
  The Rust table also accounts for the hot-key function pointer array.
- Hosted Linux, macOS and Windows jobs have been configured. No hosted
  execution, package publication or V7 runtime is claimed. The Windows
  ABI declarations and cross-compiled C tests still require a native Rust
  run on each target. See the runtime matrix in [the build guide](README.md).
