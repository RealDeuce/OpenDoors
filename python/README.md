# OpenDoors for Python

Build a BBS door as a standalone Python script. The extension uses the
safe OpenDoors Rust library and bundles the native console code. A wheel
requires CPython 3.11 or later with the GIL. Install from
[PyPI](https://pypi.org/project/opendoors/6.5.0/) in a virtual environment.

```sh
python -m pip install --only-binary=:all: opendoors==6.5.0
```

```python
from opendoors import Door

with Door.from_args(name="Hello", version="1.0", errors="replace") as door:
    door.print("Hello world! This is a very simple OpenDoors program.\n\r")
    door.print("Press any key to return to the BBS!\n\r")
    door.read_key()
```

Use one session per process. Keep `Door` on the thread that enters the
context. For asyncio, use `async with AsyncDoor(...) as door` and
`await door.read_key()`. The same wheel supports both interfaces.
See the [asyncio guide](https://realdeuce.github.io/OpenDoors/guides/python/#asyncio)
for cancellation, signal handling and an example.
Run each script in its own process. Fatal native startup errors can exit
without Python cleanup. Try `python hello.py --local` in a terminal.

Read the [guide](https://realdeuce.github.io/OpenDoors/guides/python/)
for launcher options and examples. See the [Python API reference](https://realdeuce.github.io/OpenDoors/reference/python/)
for [startup keywords and callbacks](https://realdeuce.github.io/OpenDoors/reference/python/startup/),
[operations by task](https://realdeuce.github.io/OpenDoors/reference/python/operations/)
and [types and fields](https://realdeuce.github.io/OpenDoors/reference/python/types/).
Use keyword arguments to configure a door, `dataclasses.replace` to edit a
caller profile and `with` blocks for windows, menus and file reservations.

## Operator window in 6.6.0 (unreleased)

The release verifier builds wheels with `local-display`. For a local source
build add `--features local-display` to the maturin build below. Use C17
with atomics and X11 headers on FreeBSD or Linux. Windows uses GDI.
Set `OPENDOORS_LOCAL_DISPLAY=window` and run `python examples/bitmap.py --local`
with the rebuilt wheel. See the [operator display guide](https://realdeuce.github.io/OpenDoors/guides/building/#bundled-operator-windows)
for the separate macOS text helper and SDK selection.

## Building from the source distribution

Use an environment with maturin 1.14 or newer in the 1.x series, Rust
1.100 or newer, a C99 compiler and archiver, and the dependencies in
Cargo.lock cached for offline builds. On Windows use MSVC and the Windows
SDK resource tools. Clear OPENDOORS_PREFIX and OPENDOORS_LINK to bundle
the C console library. From the unpacked archive run

```sh
maturin build --release --locked --offline --out dist
```

The archive includes the Rust crates and the native sources used to
build the wheel. To rebuild with a modified C library edit the files in
`rust/opendoors-sys/native` and build with a fresh Cargo target directory.
For a checkout build run the command in `python/`. The checkout references
the sibling Rust workspace and its original C sources directly. Use
`python/tools/verify.py` from the repository root to prepare a distribution.

## Scripted callers

The package includes `opendoors.testing`. Launch a fresh BBSDEV caller for
each test and inspect the actual bytes returned to that caller.

```python
from pathlib import Path
import sys
from opendoors.testing import run_door

args = [sys.executable, Path("examples/hello.py").resolve()]
result = run_door(args, [(b"Press any key", b"x")], timeout=5)
assert result.returncode == 0, result.stderr
assert b"Hello world!" in result.transcript
```

Use `None` as the last reply to disconnect or pass `cwd` to inspect saved
files in a test directory. A compiled door works with the same launcher.
