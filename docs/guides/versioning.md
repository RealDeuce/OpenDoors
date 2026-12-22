# Versioning and compatibility

OpenDoors retains the version notation used by the original toolkit while
also presenting releases in the three-component form expected by current
build and package tools.

## Reading an OpenDoors version

The traditional version `6.40` and the release version `6.4.0` identify the
same source. The traditional form omits the dot between the minor and patch
digits:

| Meaning | Release form | Traditional form | [`OD_VERSION`](../reference/constants/general.md) |
| --- | --- | --- | --- |
| OpenDoors 6, ABI generation 4, maintenance release 0 | `6.4.0` | `6.40` | `0x640` |

Each component is represented by one hexadecimal digit in
[`OD_VERSION`](../reference/constants/general.md). A future version that
cannot be represented this way requires an explicit revision of the version
scheme rather than silently changing the macro's interpretation.

## Compatibility promises

The three components have the following meanings:

- The **major** number identifies the public source/API generation. A change
  that requires existing door source to be rewritten increments this number.
- The **minor** number identifies the binary ABI generation. A change such as
  altering the layout of [`tODControl`](../reference/control/index.md)
  increments this number even when existing source still compiles.
- The **patch** number identifies a binary-compatible maintenance release.
  Fixes and additive interfaces may increment this number when existing
  programs and libraries remain compatible.

Windows DLL names contain the major and minor digits, such as
`ODoors64.dll`. Unix and macOS shared libraries use the same `6.4` ABI line
in their SONAME or compatibility version. Patch releases within that line do
not change the ABI name.

## Upgrading from 6.3 to 6.4

Recompile doors and plugins with the 6.4 headers and matching libraries.
On every platform [`tODInputEvent`](../reference/types.md#todinputevent)
has grown by a 32-bit field. Passing a 6.3 event buffer to the 6.4 input
functions can overwrite adjacent memory. BBSDEV.DRP UTF-8 sessions now
convert remote input to CP437 by default. Doors with their own UTF-8
decoder can call [`od_set_input_utf8(FALSE)`](../reference/api/od_set_input_utf8.md)
after initialization to keep receiving bytes.

The Windows header now requests byte packing for MinGW as well as MSVC.
A MinGW binary compiled against 6.3 reads several control fields at the
wrong offsets with the new layout. The size of
[`tODControl`](../reference/control/index.md) changed from 5,836 to 5,798 bytes on x86 and from 6,256 to 6,194 bytes on x64.
The `64` in `ODoors64.dll` identifies the ABI on **both** architectures.
Keep the DLL appropriate to the compiler, architecture and runtime with
the door. Keep `ODoors63.dll` available for existing 6.3 applications.

On Unix-like systems keep the 6.3 runtime installed for older doors.
Configure a fresh build directory and select the 6.4 SDK for new builds.
Rebuild static consumers too. Never rename an older library to satisfy
a dependency on a newer ABI.

## Tags and package versions

Git tags, GitHub Releases, CMake package files, and release asset names use
the dotted form, for example `v6.4.0`. OpenDoors' status line, sign-on text,
and other historically visible strings continue to use `6.40`.

The root `VERSION` file is the canonical dotted version. CI checks the other
representations against it before building a release.
