# OpenDoors 6.4.0 pre-release checks

Local checks on 2026-12-21 used the FreeBSD amd64 development tree,
including the Go and C++ work in progress. Repeat the applicable checks
on the final commit. The [release checklist](../RELEASING.md) covers
the separate hosted rehearsal, public tags and package publication.

## Failures observed before the changes

| Check | Initial result | After the change |
| --- | --- | --- |
| `python3 tools/check_version.py --tag v6.4.0` | Rejected the tag against 6.3.0 | Accepted the final and `-rc1` forms and rejected mismatched versions |
| `ctest --test-dir build/release-guide/native -R '^acceptance.public_surface$' --output-on-failure` after rebuilding the test | The old header failed the 6.4 ABI assertion | Passed in a fresh 6.4 build and with both installed library variants |
| `python3 rust/tools/test_sdk.py Discovery.test_abi_change` with `OPENDOORS_PREFIX` set | Accepted 6.3 headers and metadata with transport symbols | Rejected 6.3 and 6.5 and accepted a 6.4.15 fixture |
| `python3 go/tools/test_build.py Build.test_sdk_rejections` with the installed SDK on the pkg-config path | Accepted the 6.3 fixture | Rejected the old ABI |
| `python3 go/tools/test_versions.py Versions.test_release_routing` | The native workflow matched every `v*` tag | Only `v6.*` tags enter native release validation, with branch dispatch preserved |

A local fault-injection test (`python3 build/pre64/version_drift.py`)
substituted a stale 6.3.0 release heading, raw crate version and generated
Unix and Windows version constants one at a time. The original checker
accepted all four. The updated checker rejected each. To reproduce without
the local test harness, make each substitution separately in a disposable
checkout and run `python3 tools/check_version.py`.

## Local results

- **Native** — A warnings-as-errors Release build passed all 66 CTest
  cases. Both installed variants passed the external package consumer,
  all 28 installed acceptance tests and builds of the six companion C
  examples. CMake rejected the previous 6.3.0 SDK. CMake and GNU make
  emitted the `libODoors.so.6.4` SONAME.
- **ABI** — Compared all three Windows definition files with `v6.3.0`.
  Every previous export entry and ordinal was present. Both MinGW
  architectures produced `ODoors64.dll`. The public surface test passed
  under Wine with static linkage and again with the installed DLL. It
  checks the 6.4 control block size and selected offsets independently of
  regenerated bindings.
- **Initialization** — The working-tree selector included `ODInitPartTwo`,
  which uses the DLL name and status text. Its isolated tests passed on
  FreeBSD with coverage, MinGW x86 and x64 under Wine, Open Watcom DOS16
  and DOS32 (both calling conventions), and Turbo C 2.01 under DOSBox.
- **Rust 1.100.1** — `python3 rust/tools/verify.py --bindings all --extended`
  passed, including 594 ABI comparisons per linkage mode, example and
  contention tests, offline package and local Git consumers and relocated
  executables. The bundled C compilation emitted existing compiler warnings.
- **Python 3.12.16** — Both packaging tests passed. A locally built offline
  wheel installed without dependencies in an isolated environment passed
  38 tests including cross-language Vote.
- **Go 1.26.12** — Contract and resource checks, eight external build
  tests including MinGW cross-links, vet, package tests and 14 example
  tests per linkage mode passed.
- **C++20** — `CMAKE_GENERATOR=Ninja python3 cpp/tools/verify.py`
  passed the legacy consumer and 29 C++ checks per linkage mode using
  a relocated desktop SDK.
- **Repository** — The API reference and 702-item public contract checks,
  inventory, strict ownership (579/579), both strict documentation builds,
  and offline font check passed. Workflow YAML and changed shell blocks
  were checked locally.

## Outstanding evidence

No hosted workflow or release rehearsal was run for these changes.
Wine results cover the local MinGW builds. Native Windows, Linux and
macOS results, the full cross-platform unit matrix, archive attestations
and live registry installation remain unverified for this candidate.
