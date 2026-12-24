# OpenDoors 6.4.0 pre-release checks

## OpenDoors 6.40 release

[Tag `v6.4.0`](https://github.com/RealDeuce/OpenDoors/releases/tag/v6.4.0)
points to `93e4c966b770cf8abe6a8923efb96766ae9a2379`.
The [Release workflow](https://github.com/RealDeuce/OpenDoors/actions/runs/51479863551)
passed all 50 jobs after one retry for macOS arm64 runner capacity.
The release date and license notices changed after the branch rehearsal.
The tagged run included full strict coverage and acceptance.

The 13 public archives matched the individual build artifacts and combined
artifact. All 14 public files, including `SHA256SUMS`, passed GitHub
attestation verification against the tag, release workflow and commit.
The 11 SDKs had matching versions, build metadata, headers and licenses.
Both large-model DOS SDKs included `TRIO.TXT`.

On FreeBSD amd64, the source archive passed 104 native tests. The installed
SDK passed 86 C++ tests and the external consumer for each of Static and
Shared. The offline documentation index and its local links resolved.
The companion examples built with both variants.

### Public packages

- The [Go package](https://pkg.go.dev/github.com/RealDeuce/OpenDoors/v6@v6.4.0/go/opendoors)
  was indexed at `v6.4.0`. The module resolved to `v6.4.0`
  by exact version and latest lookup at release. The public checksums
  matched the rehearsal. Go 1.26.12 ran Hello with bundled, vendored
  and shared builds on FreeBSD. Windows x86 Go coverage was limited
  to cross-link checks.
- The crates.io index and downloaded archives matched the reviewed
  [opendoors-sys](https://crates.io/crates/opendoors-sys/6.4.0) and
  [opendoors](https://crates.io/crates/opendoors/6.4.0) packages. Both
  docs.rs builds succeeded. A clean FreeBSD project ran Hello with the
  release build dependencies and with Cargo's current defaults. Both
  executables also ran alone outside the application tree.
- [PyPI](https://pypi.org/project/opendoors/6.4.0/) served the four reviewed
  wheels and the Linux-built source archive from the
  [candidate run](https://github.com/RealDeuce/OpenDoors/actions/runs/51464254257).
  [Fresh installs](https://github.com/RealDeuce/OpenDoors/actions/runs/51487868608)
  checked wheel names and SHA-256 hashes and ran the 89-test suite on
  CPython 3.12 on Linux x86-64, Windows x64 and both macOS architectures.
  The Apple Silicon wheel also ran Hello on CPython 3.14.11.
  The 6.4.0 package description retains a pre-release availability sentence.
  BBS tests used disposable loopback sessions.

### Published checksums

The first three groups use SHA-256. The Go entries use the module
checksums from the fresh application.

```text
896013821b4b33073784d844a03b963d51f1530351250314cd40a4a06cd8653e  OpenDoors-6.4.0-dos-openwatcom-large.zip
b6754f984fa45d0a058077165d6d68ed9c24aed4795bbfb3f7acc555df3ef36b  OpenDoors-6.4.0-dos-turboc-2.01-large.zip
62296f31c0b55436187800eec546af3c06f62bffcf8474fe897ba1fefc0f41ef  OpenDoors-6.4.0-dos32-openwatcom.zip
8e7e043e2fb78ab6a89c22bb4525fb9bcbc93a2a92a22670ee8f9100cc64cbdd  OpenDoors-6.4.0-examples-and-docs.zip
6dd80cbb8a2f687b8b2f08679a74153a296f5b46ef9e9d744d8782a21a5a5232  OpenDoors-6.4.0-macos-arm64-11.0.tar.gz
d76025f1b5084627b740a9002010f372b73cf2697d0d34c54cbfd1529044332f  OpenDoors-6.4.0-macos-x86_64-10.13.tar.gz
0706e88610ff6b1f243cdaf32127edebd54b15e2c4f64ca124b1f8d59c541b24  OpenDoors-6.4.0-src.tar.gz
857443a8c0d341677b41205d54860161bd87382b41cfab368757fbe68311079d  OpenDoors-6.4.0-windows-mingw32-i686.zip
3233ebfd2ea87e74b05e8112137fdca429209d4d20773791e7e31e5a855e9927  OpenDoors-6.4.0-windows-mingw64-x86_64.zip
0f46701c197ff26edfe4bf932431bae9fb7db12b78aa3b98f7034bd6a2b9434d  OpenDoors-6.4.0-windows-msvc-x64.zip
3e3d228363dbfa7d81c7dbb93a18b6ae805fe7b451c61fd1d882208b5cf93e4e  OpenDoors-6.4.0-windows-msvc-x86.zip
b85dcce0d55a3ce50fdb748b84405efaafdbc12882da645153f4dada4c68424b  OpenDoors-6.4.0-windows-openwatcom-x86.zip
c1822ac87da75bd6969d13e6abd2f1e2db227649137c6ef39a80e7f87b147638  OpenDoors-6.4.0-windows-ucrt64-x86_64.zip
f3cc80c2a9dd5d32f9d80d9e2bf13dca8df4fee2b37d31a2d6af8067bd2234b6  SHA256SUMS
```

```text
cb3d25f0f09d8bc90523cf3f64bafc18a9e1d69cb00992f73fc70c09c9f9cfd1  opendoors-6.4.0.crate
f430123c44edf9b6abf98bd4ba192ec9dfc29323393f8e194a4d496869e55a7d  opendoors-sys-6.4.0.crate
```

```text
c0afb14ebc3bfb22b4fa3de284c26af11a3e7904c3bd985b9c065c8287040690  opendoors-6.4.0-cp311-abi3-macosx_10_12_x86_64.whl
9233a3ca1391075e3d3e5afbee81aa1a6973193720a5036f421f96819727364b  opendoors-6.4.0-cp311-abi3-macosx_11_0_arm64.whl
4a7cd150bac90d7c86635fca2ded5467994cfa013c65169a1b5579c3d4870efb  opendoors-6.4.0-cp311-abi3-manylinux_2_34_x86_64.whl
57259dbb67de7111fe0a5063e419d504729a2c6e938c1b8dd5a9f115c24af43d  opendoors-6.4.0-cp311-abi3-win_amd64.whl
aa0af85ee31a131960de14207fca4c2e13c442050c9570cf11b28f3c1479816e  opendoors-6.4.0.tar.gz
```

```text
github.com/RealDeuce/OpenDoors/v6 v6.4.0 h1:YldahR9DIuOAB/urvcjCQJxCBHL3X/1Ims0+7xiI2vU=
github.com/RealDeuce/OpenDoors/v6 v6.4.0/go.mod h1:TwH4Fdpp9cnsxiY3DBnHDcM9KpTQghu+zni06kDPkhA=
```

## Branch rehearsal on 2026-12-23

The [release rehearsal](https://github.com/RealDeuce/OpenDoors/actions/runs/51444498945)
on `47aa8c6974d1d3be279ab5d8bbe537e46fbae7b3` passed all 50 jobs after
four retries for macOS runner capacity. All 13 archives matched the
checksum manifest and the individually verified artifacts. The
[release date](../CHANGELOG.md#640---2026-12-23) was set to 2026-12-23
after this rehearsal.

## Earlier candidate checks on 2026-12-23

The [tested revision](https://github.com/RealDeuce/OpenDoors/commit/bdf152b6cd90dcc04d047616871010ce0f572cfe)
was `bdf152b6cd90dcc04d047616871010ce0f572cfe`.

| Hosted check | Result on this revision |
| --- | --- |
| [Build and smoke](https://github.com/RealDeuce/OpenDoors/actions/runs/51418946550) | 18 passed. GitHub cancelled macOS Debug and Release before assigning runners. |
| [Extended acceptance](https://github.com/RealDeuce/OpenDoors/actions/runs/51418956685) | 24 passed. Only macOS arm64 Shared lacked a runner. The Windows display job passed 3/3 and MinGW32 passed 47/47 Shared and 49/49 Static. |
| [Full strict units](https://github.com/RealDeuce/OpenDoors/actions/runs/51418960934) | Nine jobs passed, including native Windows x86 and x64. GitHub cancelled the unassigned macOS job. |
| [Regression](https://github.com/RealDeuce/OpenDoors/actions/runs/51418946432), [C++20](https://github.com/RealDeuce/OpenDoors/actions/runs/51418946513) and [Rust](https://github.com/RealDeuce/OpenDoors/actions/runs/51418946388) | All three workflows succeeded. |

All 22 Windows executions of `acceptance.windows_chat` passed across
build and extended acceptance. The original crashes had no native dump,
so their exact cause remains unconfirmed.

### Local macOS arm64 checks

macOS 27.3.1, Apple Clang 21.0.0, Command Line Tools SDK 27.3, CMake
3.31.3 and CPython 3.13.1. These runs cover the four unassigned jobs
locally. GitHub still reports the three affected workflows as failed.

- `python3 -B unit/tools/run.py --platform unix --coverage` passed all
  481 configurations for 465 functions. Both portable and LLVM coverage
  reports were present for every configuration. Apple Clang rejected
  the hosted Homebrew LLVM option `-Wno-unused-but-set-global`, so the
  local command omitted that suppression. Warnings remained errors and
  the strict coverage policy applied.
- Debug and Release each passed 65/65 smoke tests. With a shared-only
  arm64 SDK targeting macOS 11.0, the installed consumer passed 73/73
  extended acceptance tests, including ten transport cases.
- The first SDK rehearsal failed at `pkg_config_install` with
  `ld: library 'System' not found`. CMake selected the Command Line
  Tools compiler directly. A minimal C program reproduced the failure
  with that compiler and linked through `/usr/bin/cc`. Setting
  `export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"` before
  configuring, building and testing fixed the direct invocation.
  All 104 tests then passed. Both consumers passed against the extracted
  local SDK archive. Both libraries contained arm64 code. The dynamic
  library reported `minos 11.0` and `@rpath/libODoors.6.4.dylib`.
  The deployment target check does not establish runtime behavior on 11.0.

### Binding distribution

The [Go record](../go/VERIFICATION.md) and
[Python record](../python/VERIFICATION.md) distinguish hosted artifacts
from the local arm64 checks. The [Python release checklist](../python/RELEASING.md#collect-the-reviewed-files)
lists the distribution targets.

The PyPI JSON and Simple indexes returned HTTP 404 for `opendoors`.
The crates.io API and sparse index returned HTTP 404 for `opendoors`,
`opendoors-sys` and `opendoors_sys`. There was no public project owner
list or published 6.4.0 version to check for these names. These checks
do not reserve a name. The release owner confirmed the account and token
prerequisites for first uploads to both registries. No upload was attempted.
Recheck the names before publication and confirm ownership after creation.

## Windows acceptance on 2026-12-23

On `257dd77`, [MinGW32 Shared](https://github.com/RealDeuce/OpenDoors/actions/runs/51408825014/job/158847837770)
and [Static](https://github.com/RealDeuce/OpenDoors/actions/runs/51408825014/job/158847837959)
failed to find the Python interpreter required by the installed consumer.
The [MinGW32 smoke job](https://github.com/RealDeuce/OpenDoors/actions/runs/51408804120/job/158847172815)
passed with zero tests in the main build. Its two package consumers ran.
The workflows now pass the runner's Python path to CMake, enable testing
explicitly and fail on an empty CTest selection.

Local checks used i686 MinGW GCC 15.2.0 on FreeBSD to build separate
shared-only and static-only SDKs. Each installed SDK was tested with
`tests/acceptance` and `-DOPENDOORS_ACCEPTANCE_EXTENDED=ON`. Both builds
used `-DBUILD_TESTING=ON` and an explicit `-DPython3_EXECUTABLE` path
containing a space. Wine passed 47/47 shared and 49/49 static tests.
A missing interpreter failed configuration and `ctest --no-tests=error`
rejected an empty test directory.

The [Windows display job](https://github.com/RealDeuce/OpenDoors/actions/runs/51408825014/job/158847836958)
failed at the first `wait_for_pointer(TRUE)`. Its log did not record the
cursor handle or flags. To reproduce that assertion locally, use a
disposable copy of the test and call `ShowCursor(FALSE)` once on the
window thread before the first client check. A thread-specific
`WH_CALLWNDPROC` hook on a synchronous `WM_NULL` can do this without
changing the library. Run the display-enabled x64 MinGW build under Wine.

```sh
tools/wine-ctest --display :164 --wine /usr/local/bin/wine64.bin \
  --prefix "$prefix" --artifacts "$artifacts" --test-dir "$build" \
  -R '^acceptance\.local_bitmap(_remote)?$' --no-tests=error --output-on-failure
```

At a display count of -1, Wine returned a valid cursor handle with flags
zero. The old check failed. Checking the selected handle passed, and
deliberately leaving the cursor selected on the first hide request
failed at `wait_for_pointer(FALSE)` even with flags zero. Returning
`CLR_INVALID` on the first pixel read reproduced a separate intermittent
failure at `text_pixel != CLR_INVALID`. The bounded retry passed with both
conditions forced. Without fault injection, all three Windows display
cases passed the JUnit report check and both bitmap cases passed ten
consecutive runs each.

On `c257706` hosted [MinGW32 smoke](https://github.com/RealDeuce/OpenDoors/actions/runs/51415565285/job/158870565122)
ran 43 tests. The [shared](https://github.com/RealDeuce/OpenDoors/actions/runs/51415579214/job/158870727795)
and [static](https://github.com/RealDeuce/OpenDoors/actions/runs/51415579214/job/158870727848)
installed consumers passed 47/47 and 49/49 tests respectively.
The [display job](https://github.com/RealDeuce/OpenDoors/actions/runs/51415579214/job/158870727440)
passed the initial cursor check, then `GetCursorInfo` returned error 87
after the first hide request. The log does not establish why.

To exercise that failure path, use the Wine command above with a
disposable test copy that returns `FALSE` with `ERROR_INVALID_PARAMETER`
from the global query when the cursor handle is null. The first
`wait_for_pointer(FALSE)` failed as in CI. Querying `GetCursor` on the
window thread instead passed ten consecutive local runs and a run with
the display count at -1. Deliberately leaving the cursor selected failed
the hide check. Preventing the thread from responding also failed the
test, so a missing observation cannot count as a hidden cursor.

## Windows chat shutdown on 2026-12-23

On `6cc4bc3` the [MSVC x86 Shared job](https://github.com/RealDeuce/OpenDoors/actions/runs/51398342196/job/158811626231)
reported a segfault in `acceptance.windows_chat`. Its CTest logs had no
stack trace. The following evidence comes from MinGW shared builds under
Wine on FreeBSD.

To reproduce, use a disposable copy of `tests/acceptance/windows_chat_test.c`.
In `BeforeChat`, save the frame thread ID before confirming the close.
After sending `IDYES`, wait for `IsWindow(frame)` to become false within
the existing five-second deadline. Post `WM_NULL` to the saved thread
with `PostThreadMessage` and, if posted, allow 50 ms for delivery before
returning to the door.

Both original DLLs faulted reading the accelerator handle through a null
window data pointer. With MinGW RelWithDebInfo and Wine DLL load tracing,
the x86 fault at DLL offset `0x2fc94` read `0x20`, and the x64 fault at
`0x2e7c6` read `0x40`. Both mapped to `ODFrameTranslateAccelerator` at
`src/ODFrame.c:1654` in that revision. A native Windows dump would be
needed to confirm the same fault site in the hosted run.

The isolated regression command was

```sh
tools/unit-xvfb --display :164 run --platform windows \
  --windows-architecture x64 --cc x86_64-w64-mingw32-gcc \
  --wine /usr/local/bin/wine64.bin --function ODFrameMessageLoop --coverage
```

Before the fix, the loop fetched another message after dispatch destroyed
the frame and tried to translate a message when a sent close destroyed
the frame during `GetMessage`. Both cases and normal dispatch passed on
x86 and x64 after checking that the frame was still active before and
after the wait. On each architecture, both the original chat test and
the queued-message reproduction passed ten consecutive runs.

## Binding version alignment on 2026-12-23

FreeBSD amd64, local working tree. The binding packages now share the
native `6.4.0` version. The independent tag rehearsal in the
[Go record](../go/VERIFICATION.md) predates this change.

| Command | Before alignment | After alignment |
| --- | --- | --- |
| `python3 tools/test_version.py` | The checker accepted stale safe Rust and Python manifests and the unsuffixed Go module. | All three mismatches and raw crate drift are rejected. |
| `python3 go/tools/test_versions.py -v` | Go rejected the exact RC because the module path lacked `/v6`. | Go 1.26.12 and 1.27.5 resolve both shared tags and select the final version for latest. |
| `python3 go/tools/test_build.py Build.test_candidate_packages` | Package discovery returned unsuffixed import paths. | Only the expected `/v6` module and package appear. |

A disposable Git repository with the working tree and both 6.4 tags
on the same commit passed a Go 1.26.12 consumer rehearsal. The application
upgraded from the exact RC to the final tag, passed `go mod verify` and
ran Hello from both the module cache and a vendored build. With only
the historical tags and the RC present, direct `@latest` tried the old
stable 6.3 tag and failed. Use the exact RC until the final tag exists.

The native version checker accepted both `v6.4.0-rc1` and `v6.4.0`.
`python3 rust/tools/test_package.py` and
`python3 rust/tools/test_consumer.py Consumer.test_archives` passed with
both 6.4.0 crates. The full Go verifier (`--rust --cross-windows`)
passed nine build checks, including MinGW cross-links, and 24 example
tests per linkage mode. Windows execution remains separate.

The staged Python wheel and source archive both reported `opendoors`
version `6.4.0`. The wheel and its rebuild from the archive each passed
89 tests on FreeBSD. These tests use local inputs and do not establish
registry availability.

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

## Earlier local results on 2026-12-21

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

Repeat the [release rehearsal](../RELEASING.md#3-rehearse-the-exact-commit-on-github)
on the dated commit and verify the 13 archives and checksum manifest.
Obtain fresh Go and Python results on the reviewed revision, including
the complete macOS Python interpreter matrix. Check the exact distributions
and their hashes, review redistribution terms and obtain publication approval.
Public tag, attestation, registry and fresh-install checks follow publication.
