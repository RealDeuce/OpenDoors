# Changelog

OpenDoors release versions use dotted `major.minor.patch` notation. See the
[versioning guide](docs/guides/versioning.md) for its relationship to the
traditional OpenDoors notation.

## Unreleased

- Added `od_set_telnet_binary_fallback()` and `od_get_telnet_binary()` on
  Windows and Unix-like systems to configure inherited Telnet BINARY
  directions and inspect the effective settings and their source.

- Added `od_enable_unsolicited_output()` to defer time warnings and operator
  chat and shell requests during a transfer. Session limits remain in force.
- Added `od_reset_inactivity()` so a door can restart the caller's inactivity
  interval before restoring inactivity checks after a long operation.
- Added `od_send()` for resumable remote output with a per-call timeout and
  an input byte count. Existing display APIs and DLL ordinals are unchanged.
- On Windows, OpenDoors now sets inherited sockets to nonblocking mode so
  a full send buffer cannot stall `od_send()`. The socket remains nonblocking
  when control returns to the BBS.

- Fixed unlimited `BBSDEV.DRP` sessions appearing expired to doors. OpenDoors
  keeps `user_timelimit` at 32,767 minutes until a shorter limit is applied.
- Added an Open Watcom 32-bit flat-model DOS platform with separate register-
  and stack-convention libraries.
- Added DOS/32A- and DOS/4GW-tested runtime, ABI, personality, and FOSSIL
  coverage, including DPMI-buffered block calls with byte-call fallback.
- Added a DOS32 release SDK containing both libraries and native DOS/32A LX
  register-convention examples with the extender embedded.

## 6.3.0 - 2026-08-08

Traditional OpenDoors version: 6.30.

- Added maintained CMake builds for shared and static libraries on current
  Windows, macOS, and Unix-like systems.
- Added installable CMake package targets and a two-header public SDK.
- Added dynamically sized virtual screens and size-aware screen save and
  restore functions without changing existing screen interfaces.
- Added modern Markdown reference documentation and GitHub Pages publishing.
- Restored and tested 16-bit DOS builds with Open Watcom and Turbo C 2.01.
- Restored the documented DOS personality SDK and its standard personalities.
- Added warning-clean compatibility paths for modern, Watcom, Turbo C,
  Borland, and Microsoft compiler families.
