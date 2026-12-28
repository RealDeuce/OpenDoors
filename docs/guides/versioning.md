# Versioning and compatibility

OpenDoors retains the version notation used by the original toolkit while
also presenting releases in the three-component form expected by current
build and package tools.

The C library and C++, Go, Python and Rust bindings share a release version.
Update them together when opening a new release line.

## Current development release

**6.6.0 is unreleased.** The last final release is 6.5.0. Choose the
version once for the cumulative changes since the last final tag. Add
further compatible features and fixes to 6.6.0 until it ships. A new
feature during this cycle does not require 6.7.0.

## Reading an OpenDoors version

The traditional version `6.60` and the release version `6.6.0` identify the
same development source. The traditional form omits the dot between the minor and patch
digits:

| Meaning | Release form | Traditional form | [`OD_VERSION`](../reference/constants/general.md) |
| --- | --- | --- | --- |
| OpenDoors 6, ABI generation 6, maintenance release 0 | `6.6.0` | `6.60` | `0x660` |

Each component is represented by one hexadecimal digit in
[`OD_VERSION`](../reference/constants/general.md). A future version that
cannot be represented this way requires an explicit revision of the version
scheme rather than silently changing the macro's interpretation.

## Compatibility promises

The three components have the following meanings:

- The **major** number identifies the public source/API generation. A change
  that requires existing door source to be rewritten increments this number.
- The **minor** number advances for new public functionality in any language.
  It also identifies the native binary ABI generation.
- The **patch** number identifies a compatible maintenance release for fixes.

Use the release version to select the minimum supported SDK. When using
an installed SDK, [compile and link a feature check](../reference/constants/general.md#sdk-feature-checks)
to catch mismatched headers and libraries.

Windows DLL names contain the major and minor digits, such as
`ODoors66.dll`. Unix and macOS shared libraries use the same `6.6` ABI line
in their SONAME or compatibility version. Patch releases within that line do
not change the ABI name.

## Upgrading to 6.6

Build matching headers, libraries and bindings from this checkout. Keep
the 6.5 runtime for existing binaries. The new shared library names use
the 6.6 ABI generation even though the first change only adds build options.

## Upgrading to 6.5

Rebuild with the 6.5 headers, bindings and libraries together. Keep the
6.4 runtime installed for existing binaries. The new entry points require
the 6.5 SDK even though the 6.4 control and input record layouts still
apply. Use `ODoors65.dll` for both x86 and x64, matching the architecture
and runtime of the application. The `65` identifies the ABI.

Review [caller identity and save keys](common-tasks.md#choose-a-caller-and-save-key)
before deploying to existing players. Check for account numbers that
overflowed the previous conversion and for Wildcat companion files that
supply a different name or alias. Preserve the original files until you
have verified both account lookup and writeback.

### Applications built with 6.3 or earlier

On every platform [`tODInputEvent`](../reference/types.md#todinputevent)
now includes `btFlags` and the 32-bit `dwCodePoint`. Passing a 6.3 event buffer to the 6.5 input
functions can overwrite adjacent memory. BBSDEV.DRP UTF-8 sessions now
convert remote input to CP437 by default. Doors with their own UTF-8
decoder can call [`od_set_input_utf8(FALSE)`](../reference/api/od_set_input_utf8.md)
after initialization to keep receiving bytes.

The control record now stores a 16-bit reported width and a byte-sized
status-line index. [Session credit](../reference/control/caller.md#user_account_credit)
has its own name. Both historical C aliases still select NetMail credit.
On 32-bit Windows, built-in components and personalities now match
[`ODCALLBACK`](../reference/constants/general.md#odcallback). Remove casts used
to assign these functions to callbacks and rebuild any import libraries.
Unix and Windows consumers must use four-byte enums. The public header
rejects incompatible widths even when the compiler accepts the declarations.

The Windows header now requests byte packing for MinGW as well as MSVC.
A MinGW binary compiled against 6.3 reads several control fields at the
wrong offsets with the new layout. The size of
[`tODControl`](../reference/control/index.md) changed from 5,836 to 5,796 bytes on x86 and from 6,256 to 6,192 bytes on x64.
Keep the corresponding 6.3 runtime available for existing 6.3 applications.
Configure a fresh build directory and select the 6.5 SDK for new builds.
Rebuild static consumers too. Never rename an older library to satisfy
a dependency on a newer ABI.

### Fixed-size strings

The following limits apply to the strings stored in
[`tODControl`](../reference/control/index.md). Each array also reserves
one byte for the terminating NUL. A drop-file format can impose a smaller
limit.

| Fields | Maximum bytes of text |
| --- | ---: |
| [Caller name](../reference/control/caller.md#user_name) and [handle](../reference/control/caller.md#user_handle) | 35 |
| [Caller location](../reference/control/caller.md#user_location) | 25 |
| [System](../reference/control/caller.md#system_name) and [sysop](../reference/control/caller.md#sysop_name) names | 39 |
| [Legacy `info_path` array](../reference/control/connection.md#info_path) | 59 |
| [Log filename](../reference/control/customization.md#od_logfile_name) and [swap path](../reference/control/customization.md#od_swapping_path) | 79 |

Use [`od_set_dropfile_path()`](../reference/api/od_set_dropfile_path.md) for longer paths.
For `BBSDEV.DRP` and `DOORDROP.INI`, paths supplied through environment variables and caller identifiers
are independent of these buffers. Use [`od_get_user_id()`](../reference/api/od_get_user_id.md)
for account lookups.

## Tags and package versions

The current development build displays `6.60` in its status line and
sign-on text. CMake, the C++ SDK, both Rust crates and the Python
distribution use `6.6.0`. A version in the tree does not imply publication.

The previous release tag `v6.5.0` identifies both the GitHub release and the Go module
`github.com/RealDeuce/OpenDoors/v6`. Go requires the major version suffix
on the module path. Import the [Go package](go.md) as
`github.com/RealDeuce/OpenDoors/v6/go/opendoors`.

The root `VERSION` file is the canonical dotted version. CI checks the other
representations against it before building a release.
