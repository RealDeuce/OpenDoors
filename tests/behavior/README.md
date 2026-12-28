# Cross-language caller tests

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

Use `python3 tests/behavior/check.py --bundled-x11 --case bitmap` to run
the same bitmap exercise with Go, Rust and Python built from bundled sources.
Only C and C++ link to the temporary SDK in that run.

Each consumer in `tests/behavior/testdata` uses the public API. The runner
starts a new process for each session, waits for the actual prompt before
sending input, compares wire bytes and session observations with explicit
expectations, and inspects the file after shutdown. C uses
[explicit overrides](../../docs/reference/api/od_set_overrides.md). The other four
use [portable arguments](../../docs/guides/launcher-options.md). The historical C
parser retains its own spelling, precedence and process-exit behavior.

`tests/behavior/scope.tsv` assigns every native function and personality
function to a review area. A case name identifies **partial evidence** for
that precise comparison. An `open` row awaits review. An `isolated` row
records a separate review with narrower evidence. The checker rejects
missing, duplicate and stale functions or scenario references and reports
the current counts. Existing per-language and platform tests remain
separate evidence.

The suite exercises each scenario in five languages. It checks invalid
invocations and combined help in the four portable parsers and launches
the five Hello examples through the [caller harness](../../docs/reference/python/testing.md).
Check async behavior, third-party installations, Windows and DOS separately.
Use the binding inventories to review field and flag coverage.
