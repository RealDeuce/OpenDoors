# OpenDoors for C++20

Use the hosted SDK from the same revision and include `<opendoors.hpp>`.
The binding is header-only. Link the existing native library once. Start
with the [application guide](../docs/guides/cpp.md) for a two-file project.

The [C++20 API reference](../docs/reference/cpp/index.md) covers session ownership,
display, input, binary transfers and shared files.

To build all four doors from the repository root with an installed SDK,
run the following commands. Choose a writable working directory for the
example data.

```sh
cmake -S cpp -B build/cpp -DCMAKE_PREFIX_PATH=/path/to/sdk \
    -DOPENDOORS_VARIANT=Static -DBUILD_TESTING=OFF
cmake --build build/cpp --config Release
./build/cpp/hello --local --silent
```

For multi-configuration generators use the Release subdirectory. Choose
`Shared` to use the SDK runtime library or `StaticMT` for the separately
built static MSVC runtime variant. The project selects console components
on Windows. No Python interpreter is needed to build the examples alone.

| Example | Try it |
| --- | --- |
| [Hello](examples/hello.cpp) | Greet a local or remote caller and wait for a key. |
| [Vote](examples/vote.cpp) | Add a question and vote from separate nodes sharing a directory. |
| [Ski](examples/ski.cpp) | Steer with arrows or A and D. Press Q to save a score. |
| [Binary](examples/binary.cpp) | Launch with an inherited remote stream and an ODBIN1 client. |

The [contract table](contract.tsv) tracks native coverage and the test
owner for each binding operation. See [settings, editors and operator
display](../docs/reference/cpp/capabilities.md) for typed field access,
callbacks, bitmap graphics, process launching and platform support.
The C++ door owns V6 initialization, hooks and shutdown. C compatibility
aliases and compiler definitions retain their [native test evidence](../tests/acceptance/public-contract.json).

For an offline check with an installed compiler, CMake, Python 3 and a
symbol inspection tool, run `python3 cpp/tools/verify.py` from the root.
This builds temporary SDKs and applications, runs both linkage modes
and exercises the other bindings' Python fixtures without building
those bindings. See [verification](VERIFICATION.md) and the
[release checklist](RELEASING.md).
