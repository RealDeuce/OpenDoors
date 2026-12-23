# Python verification record

## 6.4.0 wheel rehearsal

On 2026-12-23 the [Python workflow for `257dd77`](https://github.com/RealDeuce/OpenDoors/actions/runs/51408804111)
had four successful wheel jobs. The native and Python binding inputs
were unchanged through `bdf152b`. Each job built on CPython 3.12 and
tested both the staged wheel and a rebuild from its source archive.
The additional 3.11 and 3.13–3.15 jobs passed on Linux and Windows.
The eight additional Mac jobs were cancelled. This run supplies
rehearsal evidence only. Collect new artifacts from the reviewed commit.

All downloaded files matched the SHA-256 digests in the job logs and
passed `python3 -m twine check --strict`. The wheels have the
`cp311-abi3` tag, require Python 3.11 or newer and contain the license
and Trio notice. Their metadata names `opendoors` version `6.4.0`.

| Platform | Binary checks | Rehearsal wheel SHA-256 |
| --- | --- | --- |
| [Linux x86-64](https://github.com/RealDeuce/OpenDoors/actions/runs/51408804111/job/158847172299) | Maturin emitted `manylinux_2_34_x86_64`. `readelf` showed a highest required glibc version of 2.34 and imports of libc, libgcc_s and the ELF loader. | `e291340626856949bf9ece41178f6ebbf1948ba8bb2b419eb3db2c61e5fcb6c8` |
| [Windows x64](https://github.com/RealDeuce/OpenDoors/actions/runs/51408804111/job/158847172275) | PE32+ console extension with `python3.dll`, Windows and MSVC runtime imports. | `76dd93fd699dec4333a45b2e3b3d690024aff5d64430766df73740039256bcab` |
| [macOS Intel](https://github.com/RealDeuce/OpenDoors/actions/runs/51408804111/job/158847171954) | x86-64, Mach-O minimum 10.12, SDK 15.5. | `058dc8249f225d9ae1521f9014042e229c7273c06b99175f9fe37859c6fa740c` |
| [macOS Apple Silicon](https://github.com/RealDeuce/OpenDoors/actions/runs/51408804111/job/158847173831) | arm64, Mach-O minimum 11.0, SDK 26.5. | `9149fbfda8e76f772e905b9e97b6f3525e94ab3a6f64a0b0d84ca5cc0061ed87` |

Neither Mac extension depends on an installed OpenDoors library.
The Linux and both Mac source archives were byte-identical, SHA-256
`dabcf1519345291f4df99fd2d4eb04626da79635fce35c36b117d0ecf6820a8d`.
All four archives contained the same 217 files. Windows used CRLF
in 209 files. Normalizing those line endings for comparison removed all
content differences. Use one unchanged source distribution as described
in the [collection checklist](RELEASING.md#collect-the-reviewed-files).

### Local arm64 evidence

On macOS 27.3.1 with Apple Clang 21 and SDK 27.3, the same hosted arm64
wheel passed all 89 tests on each of CPython 3.11.18, 3.13.1, 3.14.11
and 3.15.3. Each run used a fresh environment, GIL-enabled Python and
the C and Rust Vote examples. Together with the hosted 3.12 run, this
covers 3.11 through 3.15 on arm64. On Intel macOS only 3.12 ran.

A separate `bdf152b` source rehearsal used CPython 3.13.1, Rust 1.100.1,
maturin 1.17.0 and mypy 2.5.0. With `SDKROOT` set from `xcrun` and both
lockfiles available offline, `python3 -B python/tools/verify.py --offline`
passed. The primary wheel and the rebuild from the source archive each
passed all 89 tests. The source archive matched the Linux digest above.
The local wheel used the same platform tag as the hosted wheel but was
built with a different toolchain. Keep it separate from the upload set.

## Hello, Grand Slalom and Vote

Tested the scripts on FreeBSD 15.2-RELEASE amd64 with CPython 3.12.16
and the wheel from `b7451a2`. Run from the repository root with `$PY`
pointing to the interpreter in the wheel's environment. For the native
comparisons, build `ex_hello`, `ex_ski` and `ex_vote` together and set
`PYTHON_DOOR_C_VOTE` to the absolute path of `ex_vote`. Set
`PYTHON_DOOR_RUST_VOTE` to the Rust Vote executable.

### Initial failures

```sh
"$PY" -I -B -m unittest discover -s python/tests -k Doors.test_collision -k Doors.test_ski -k Doors.test_hello -k Doors.test_vote_menu -v
"$PY" -I -B -m unittest discover -s python/tests -k Doors.test_ski_course -k Doors.test_ski_ranking -k Doors.test_local_ski -k Doors.test_vote_open -k Doors.test_vote_pages -k Doors.test_vote_errors
"$PY" -I -B -m unittest discover -s python/tests -k Doors.test_ski_linefeed -k Doors.test_vote_write_errors -k Doors.test_vote_user_error -k Doors.test_vote_errors -k Doors.test_c_ -k Doors.test_rust_vote -v
"$PY" -I -B -m unittest discover -s python/tests -k Doors.test_ski_scores -k Doors.test_ski_ranking
"$PY" -I -B -m unittest discover -s python/tests -k Doors.test_vote_last_slot
```

1. Hello printed a personalized greeting. Ski started immediately and
   Vote lacked the C menu and return prompt.
2. Ski lacked the course model and dated ranking checks and exited with
   status 0. Vote lacked the C prompts for open questions, pagination and
   file errors.
3. Vote missed the DOS record diagnostic and the user and question write
   errors. The initial Ski test incorrectly expected LF to start a race.
   A native run and `od_get_key` confirmed that V6 discards LF. The
   corrected test checks that LF followed by E exits directly.
4. Ski rejected dated `SKI2` records. The new tests also check that saving
   leaves incompatible files intact.
5. A second voter could take the last free answer slot while the first
   was typing. The first caller lost the session without the warning.
   The test now checks the saved answer, rollback and successful retry.

### Reruns

The focused checks passed after the changes. The socket tests compare
the C and Python output byte for byte through Hello's prompt, Ski's
first frame and a Vote ballot and results screen in plain and ANSI
modes. Separate checks cover UTF-8 and AVATAR rendering, local exit
status, concurrent voters and C and Rust Vote data exchange. A local
UTF-8 pseudoterminal run showed the colored course and trail. A separate
two-player run checked Python and Rust reading each other's dated scores.

## Python binding coverage review

Tested on FreeBSD 15.2-RELEASE amd64 with CPython 3.12.16, starting
from `c9e4340`. The [operation map](tests/test_surface.py) checks the
installed module against the safe Rust reference. It accounts for Python
properties, keyword arguments, context managers and operations combined
under a single signature. It checks record fields and configuration names
against the Rust declarations and checks manual coverage for all 133 public
door members, exports, fields and enum members.

### Initial failures and focused reruns

Run these commands from the repository root. `$PY` is the Python executable
in the isolated test environment. The first tests used the previous binding.
The following groups document the failures observed before each fix.

```sh
"$PY" -I -B -m unittest discover -s python/tests -k test_profiles -k test_settings -k test_native_options -k test_operator -k test_display -k test_programs -k test_socket
"$PY" -I -B -m unittest discover -s python/tests -k Doors.test_terminal -k Doors.test_configured -k Doors.test_bitmap -k Sessions.test_local
"$PY" -I -B -m unittest discover -s python/tests -k Sessions.test_profiles -k Sessions.test_settings -k Sessions.test_native_options -k Sessions.test_operator -k Sessions.test_display -k Sessions.test_programs -k Sessions.test_socket -v
(cd rust && cargo test --locked --offline -p opendoors --features binding --test binding)
"$PY" -I -B -m unittest discover -s python/tests -k Sessions.test_resources -k Sessions.test_codec -k Sessions.test_startup_callbacks -k Sessions.test_locale -v
"$PY" -I -B -m unittest discover -s python/tests -k Sessions.test_prompt_namespaces -k Sessions.test_custom_endpoints -v
"$PY" -I -B -m unittest discover -s python/tests -k Sessions.test_shutdown_failures
"$PY" -I -B -m unittest discover -s python/tests -k Surface.test_usage
```

- The first two commands exposed missing session APIs and four missing
  example scripts. After refining the interface to use direct keyword
  arguments, the seven focused session tests failed on `User.menu_stack`,
  `HEADER_VERSION`, `native_args`, `before_chat`, `ColorWord`,
  `split_command_line` and `socket`. Building the old extension against
  the current Rust crate also failed with E0277 because the builder
  contained thread-bound callbacks when moved into a detached closure.
- Cargo initially rejected the missing `binding` feature. The separate
  window handle refactor preserved behavior. All five existing Rust
  screen tests passed before and after that refactor.
- The codec overrode the string enum's own `encode` method. A second
  reservation reached the registry and produced a parameter error.
  The paired startup callback and locale checks already passed.
- Two prompt selectors with the same spelling collided as dictionary
  keys. Passing a Boolean socket exposed an internal attribute error.
- An exit hook exception hid a simultaneous drop-file rewrite error.
  A hook raising `OwnershipError` also needed to leave the session closed.
- The portable launcher synopsis `USAGE` was missing.

The focused checks passed after the changes. Documentation edits have no
separate behavior change. The installed-package tests check the reference
examples for Python syntax and the navigation for missing pages.

### Local results

`python3 python/tools/verify.py --offline` used a temporary output directory
and the local crate cache described below. Both the primary wheel and the
independent rebuild from the source archive passed all 69 installed tests,
including the C and Rust Vote checks. Strict mypy passed for the package,
example scripts and external consumers. The safe crate passed all 74
tests including doctests with the optional binding support enabled.

```sh
(cd rust && cargo fmt --check)
(cd rust && cargo clippy --offline --locked -p opendoors --features binding -- -D warnings)
(cd rust && cargo test --offline --locked -p opendoors --features binding)
PYTHONDONTWRITEBYTECODE=1 python3 unit/tools/inventory.py --check
PYTHONDONTWRITEBYTECODE=1 python3 unit/tools/check.py
```

The native inventory and ownership checks passed for all 579 functions.
The public contract covered 702 items. The shared API documentation check
initially reported missing C reference links on 18 C++ pages. Linking the
existing terms to their definitions resolved those findings. The version
check and strict builds of both the development and release manuals passed.

A separate local check extracted the 133 `Door` examples, type-checked
them and ran each against the rebuilt wheel in its own process. It used
local or loopback TCP sessions with a headless operator display, test files
and scripted input. All examples completed. Windows console helpers and
live graphics require separate testing on compatible systems.

The first run uncovered a native session limitation. With the same child
command in two local and two explicit TCP sessions, the child printed
`42` in all four runs. Both local calls to `run_program` returned the
requested exit status 23. Both socket calls raised `SessionEnded`. The
wait path in `src/ODSpawn.c` calls `ODComOpen` to resume communications.
In `src/ODCom.c`, sockets are opened by `ODComOpenFromExistingHandle`.
The Python reference describes the risk and uses a local example.
No operating system comparison was performed.

## Candidate 0.1.0 with OpenDoors 6.4.0

On 2026-12-21 the [API review](#python-api-review) used an isolated
copy of `49c0b04` with the Python changes and guide overlaid. This
excluded concurrent edits to the other bindings. The offline verifier
ran on FreeBSD amd64 with CPython 3.12.16. The primary wheel and the
wheel rebuilt from the source archive each passed all 47 installed
tests, including both Vote interoperability checks. Strict mypy passed
for the package, examples and external consumers. The Rust transport,
inventory, ownership (579/579), API, public contract (702 items), version
and both strict documentation checks passed.

`python3 -m twine check --strict build/python-dist-api/*` passed with
Twine 7.0.0. The two artifacts below are local verification outputs.
Their Python sources match the reviewed files. The FreeBSD wheel is
for local use. Repeat verification on the final release commit.

| Artifact in `build/python-dist-api/` | SHA-256 |
| --- | --- |
| `opendoors-0.1.0-cp311-abi3-freebsd_15_2_release_amd64.whl` | 69f8fb0613907eaf9c244637f4f0850976488729c05c6d554fbd4a64ef40c0df |
| `opendoors-0.1.0.tar.gz` | 5d603285445c294060a62aca22eab500870b53f919029da0e2cb7c52f2bf17ad |

## Original 0.1.0 prototype

Local run on 2026-12-21 in the OpenDoors working tree based on
`f9a40c6`. The tree includes the owned Rust output suppression scope.
The build used FreeBSD 15.2-RELEASE amd64, CPython 3.12.16, pip 23.3.2,
maturin 1.16.0, mypy 2.4.1, Rust and Cargo 1.100.1, PyO3 0.30.1 and
Clang 21.1.8. Both artifacts use the bundled console library from this
tree. The package remains unpublished.

| Artifact in `build/python-dist/` | SHA-256 |
| --- | --- |
| `opendoors-0.1.0-cp311-abi3-freebsd_15_2_release_amd64.whl` | bb5a91a1db4c9cb23a7249a9da0797325b6ca78b617e59f7390dc4d8efc074fe |
| `opendoors-0.1.0.tar.gz` | ee8ea50e52fb5b69afbf329d724dda70470c4a0a1b1d3369a1defd877ee021be |

## Reproduce

From the repository root with the [build prerequisites](RELEASING.md)
and cached dependencies available, run

```sh
PYTHONDONTWRITEBYTECODE=1 python3 python/tools/verify.py --offline
```

This host had PyO3 in the FreeBSD ports distfile cache. The run used a
local Cargo directory source assembled from those archives and the
existing Cargo crate cache. In this workspace set
`CARGO_HOME="$PWD/build/python-dev/cargo"` in the command environment
to reuse it. Other hosts can use an ordinary populated Cargo cache.
Both Cargo and pip ran offline. No third-party downloads were needed.

The verifier creates a staged source tree in a temporary directory,
checks the archive against it, builds the wheel and independently
compiles a second wheel from the unpacked distribution. It uses fresh
environments without compilers on the installation and test PATH,
disables index resolution, clears external loader overrides, runs Python
in isolated mode and checks that the imported package comes from the
environment. Loader inspection found libthr, libgcc_s, libc and libsys.
A separate consumer passed strict type checking and exercised a session
from outside the source tree for each wheel.

## Results by milestone

| Step | Local evidence |
| --- | --- |
| 1. Extension and packaging | PyO3 ABI3 build, independent lockfile, bundled library, clean imports, dependency inspection and source rebuild passed. |
| 2. Lifecycle | Fresh child per session. Tested validation before claim, repeated initialization, thread access, forgotten handles, reload, explicit closure, native exit, interrupts and simultaneous body and cleanup errors. |
| 3. Values | Local, DOOR.SYS, DOOR32 and BBSDEV data, UTF-8 caller identity, node overrides, time and inactivity changes, snapshots after close and unchanged read-only records passed. |
| 4. Display and input | Cell and transcript checks, literal output, colors, bounds, saved screens, CP437, fragmented UTF-8, keyboard editing, source and scan codes passed. |
| 5. Waits | A Python timer advanced during input. SIGINT interrupted a waiting main thread. A reentrant call from the handler was rejected. Expiry and timed reads passed. |
| 6. Services | Checked competing remote nodes, cancelled requests, reacquisition, callable errors, nested suppression, notifications, log, menu, paging, partial raw sends and Telnet STATUS changes. |
| 7. Examples | Hello, SQLite Trivia, Vote, Ski and Binary ran under the loopback BBS launcher. Vote shared records with the native C and Rust programs and handled eight simultaneous nodes. Trivia tested guest play, repeated rounds, concurrent callers and a locked database. |
| 8. Distribution | Both installed packages passed 38 tests each, with the C and Rust Vote binaries available. Strict mypy passed for seven package and example files and both external consumers. Staging, Rust contract, Clippy, inventory, strict unit ownership (579/579), public contract (702 items), version, API documentation and both strict MkDocs builds passed. |

The two guide scripts also ran on a local pseudo-terminal using the
installed candidate. Hello accepted a key and the custom parser displayed
its title. The Rust console build emitted existing C warnings for unused
code, unused parameters and a partial initializer. The Python extension
passed Clippy with warnings denied.

Additional regressions run from the repository root with the same cache
included the following. The example command uses the freshly built C
executable and bundled Rust examples.

```sh
cargo fmt --manifest-path rust/Cargo.toml --check
cargo test --manifest-path rust/Cargo.toml --workspace --locked --offline
cargo clippy --manifest-path rust/Cargo.toml --workspace --all-targets --locked --offline -- -D warnings
RUSTDOCFLAGS="-D warnings" cargo doc --manifest-path rust/Cargo.toml --workspace --no-deps --offline --locked
cargo build --manifest-path rust/Cargo.toml --offline --locked -p opendoors --examples
python3 rust/tools/test_examples.py --extended --c-vote build/python-dev/native/bin/ex_vote
```

The Rust fixture refactor introduced a per-application launch command and
configurable terminal encoding for shared transcripts. Existing Rust
checks passed before and after the refactor. This change to the test
harness alone did not require a new failing application test.

## Test-first record

Run Python tests with the candidate installed in a clean environment.
During development the targeted invocations below first failed as
described. The same selections passed after the respective changes and
are included in the installed-package runs.

| Command | Observed failure before implementation |
| --- | --- |
| `python3 -m unittest discover -s python/tests -k test_local` | The initial Hello lifecycle could not import `opendoors`. The remaining first five session tests also failed before the package existed. |
| `python3 -m unittest discover -s python/tests` | Caller, terminal and wait cases lacked `system`, `Inactivity`, `Color` and `key_pending`. |
| `python3 -m unittest discover -s python/tests -k test_line -k test_interrupt` | Missing `read_line` and `read_key`. |
| `cargo test --manifest-path rust/Cargo.toml --locked --offline -p opendoors --test transport` | E0599 for the missing owned `suppress_unsolicited_output` method. |
| `python3 -m unittest discover -s python/tests -k test_services -k test_raw_local` | Missing `NotificationKind` and `SendError`. |
| `python3 -m unittest discover -s python/tests -p test_doors.py` | Launcher could not find the five standalone example scripts. |
| `mypy --strict python/py python/examples` | Missing private extension stubs and untyped results. |
| `python3 python/tools/test_package.py` | The standalone staging tool was missing. The archive check later caught build output in the staging tree. |
| `python3 -m unittest discover -s python/tests -k foreign_scope -k test_order -k test_cli` | Nested entry from another thread succeeded, out-of-order exit left output suppressed, and the CLI accepted signed node numbers. |
| `python3 -m unittest discover -s python/tests -k rect_edges` | The native integer conversion accepted a Boolean rectangle edge. |

The public Python test ownership map is in `tests/test_surface.py`.
The private Rust backend continues to use `rust/contract.tsv` and the
native public acceptance contract. No native test hooks or waivers were
added.

### Python API review

The initial checks used the installed FreeBSD 6.4 wheel built from
`1fae745`. In the commands below, `$PY` is the isolated environment's
interpreter. Run the commands from the repository root.

```sh
"$PY" -I -B -m unittest discover -s python/tests -k test_scope -k test_sleep_none -k test_public_validation -k test_double_error -k test_exports -k test_operation_help -v
mypy --strict --python-executable "$PY" python/tests/typing_consumer.py
"$PY" -I -B -m unittest discover -s python/tests -k test_line_endings -v
"$PY" -I -B -m unittest discover -s python/tests -k test_scope_decorator -k test_scope_cleanup -v
```

- The first seven runtime checks exposed a consumed suppression scope
  after a wrong-thread exit, an internal attribute error on reentry,
  `sleep(None)` waiting until interrupted, invalid flags and colors
  accepted, and missing parameter names or incorrect exception types.
  Native shutdown errors lacked named fields. The package lacked
  `__all__` and 26 public operations lacked help text.
- The installed-package type check reported ten diagnostics. Blocking
  reads incorrectly included `None`, native error fields were unknown
  and invalid encoding policies passed type checking.
- The loopback line test failed on the second answer. A delayed LF after
  CR produced an empty answer. The test also covers a timeout between
  CR and LF, intentional blank lines and a switch to raw input.
- During the fix, the first explicit suppression manager failed the
  decorator check with `TypeError` because it was no longer callable.
  The paired cleanup check already preserved both exceptions.

All ten focused runtime checks and the external mypy check then passed.
The verifier runs the consumer typing assertions against each installed
wheel, including checks that mypy rejects invalid encoding policies.

## Limits and release gates

The original local checks used FreeBSD amd64 with CPython 3.12. The Python
workflow targets Linux x86-64, both macOS architectures and Windows x64.
It builds with 3.12 and exercises the same wheel on 3.11 and 3.13–3.15.
See the [6.4.0 results](#640-wheel-rehearsal) for subsequent coverage.
Recheck the release artifacts on the selected revision. Windows omits the GUI
C Vote interoperability test and POSIX-specific signal and pipe checks.
The ABI3 filename alone does not establish support on another interpreter.

Loopback drop files exercise real native sessions. Live BBS installations,
remote registry publication, alternate SDK linkage, free-threaded Python,
subinterpreters and V7 remain outside this evidence. See the
[release checklist](RELEASING.md) before distribution.

## Asyncio session checks

These checks used the locally built wheel in an isolated environment on
FreeBSD. Commands below use that environment's Python from the repository root.

- `python -I -B -m unittest discover -s python/tests -p test_async.py -v`
  initially failed because the package lacked `AsyncDoor`. Further cases
  caught copying a live handle and skipping the exit callback for an
  unclosed session. All passed after guarding ownership and adding cleanup.
- `python -I -B -m unittest discover -s python/tests -p test_session.py -k line`
  passed before and after sharing the synchronous line editor with the
  coroutine implementation. Editing behavior was unchanged.
- `python -I -B -m unittest discover -s python/tests -v` exposed an intermittent
  interpreter abort in `PyGILState_Release` during finalization. Closing the
  dispatcher now waits for worker cleanup with the GIL released. A separate
  cancellation reproducer released the last handle on the worker itself
  and triggered a self-join failure. The [Rust regression test](../rust/VERIFICATION.md#optional-async-sessions)
  covers this path. The reproducer exited cleanly and all 88 tests passed
  with the rebuilt wheel, including the C and Rust interoperability checks.

Strict mypy checks passed for the package, examples and installed consumer.
