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

The [terminal services design](terminal-services.md) evaluates the standalone
local editor and retained Unicode canvas separately. Both need target-specific
prototypes before a public API decision.

## Phase 3. Release criteria

**6.5.0 is blocked.** Keep the shared release under Unreleased until all
four ports have tried the new APIs and we have reviewed their feedback.
Every change we decide belongs in OpenDoors blocks 6.5.0 until it is
implemented, documented and verified across the applicable interfaces.
This includes small refinements even when the reporting door can ship
without them.

| Port | Feedback | Open questions |
| --- | --- | --- |
| [Iron Ox](behavior-audit.md#phase-3-feedback-from-the-rust-port) (Rust) | Received | Can the game service lock waits with the existing safe API? Which zero-baud Unix callers should be local? |
| [Potshop](behavior-audit.md#phase-3-feedback-from-the-python-port) (Python) | Received | How should pause colors, selection styling and on-demand pages work? |
| [Sherlock](behavior-audit.md#phase-3-feedback-from-sherlock) (Go) | Received | Test custom door messages and permissive editing together. Review pause without newline, Telnet CRLF, DOOR32 harness support and inspection of launcher flags. |
| [BBSGolf32](behavior-audit.md#phase-3-feedback-from-bbsgolf32) (C++) | Received | Review retained rendering, standalone terminals, inspected baud and display permission, format ordering, native paths and locks, physical size and C++ scalar encoding. |

All four ports have reported. The open questions above still require
decisions and the resulting changes need verification before release.

For each open item, record the agreed OpenDoors change and its verification
or explain why it belongs in the application. Check the result with the
affected port before closing the item.

## Handoff for phase 3

The [porting guide](../guides/porting-6.5.md) lists the public entry points
and trials for Iron Ox, Sherlock, Potshop and BBSGolf32. The results below
are from the end of phase 2.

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
acceptance executables also ran under Wine. Native Windows process and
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
