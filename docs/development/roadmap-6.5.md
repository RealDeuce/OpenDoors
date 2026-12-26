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

## Handoff

Record which workarounds the public interfaces replace in Iron Ox, Sherlock,
Potshop and BBSGolf32. Include test commands and platform limitations. The
door authors will update the applications and gather fresh feedback for
phase 3.
