# Changelog

OpenDoors release versions use dotted `major.minor.patch` notation. See the
[versioning guide](docs/guides/versioning.md) for its relationship to the
traditional OpenDoors notation.

## Unreleased

The shared release target for the C library and all four bindings is 6.5.0.

- SDK revision 9 lets the kernel drain final input and record carrier loss
  when a remote peer closes during a poll. C++ input readers use default
  policy arguments. Python navigation results now have normal tuple truth
  values. Check `result is None` and then `result.selected`. See the
  [SDK 9 migration notes](docs/guides/porting-6.5.md#updating-from-sdk-revision-8).
- SDK revision 8 consolidates the development interfaces for inspection,
  launch identity, accounting, time budgets, prompts, presentation, text
  fitting and file locks. Rebuild all components together. See the
  [migration table](docs/guides/porting-6.5.md#updating-from-sdk-revision-7).
- The independent writeback diagnostic includes the affected path,
  failure category, native code and runtime error. A changed Wildcat companion can now return native error 4
  where SDK 6 returned 8. See the [upgrade notes](docs/guides/porting-6.5.md#updating-from-sdk-revision-6).
- Check Wildcat companions for C++ `fields::info_path` and Go native
  arguments. Separate Unix startup error messages from the failing path.
- Accept padded DOOR32 minute balances and preserve sub-minute time with
  tab-prefixed DOOR.SYS or CHAIN seconds. Python continuation fixtures
  now allow an embedded byte 0x1A.
- SDK revision 6 exposes the host writeback result after automatic shutdown.
  Report stale Wildcat returns and check known companion files before startup.
  [Review name-based saves and companion policy](docs/guides/porting-6.5.md#updating-from-sdk-revision-5).
- Retain sub-minute balances with a leading plus sign. Accept padded legacy
  ports and negative DOOR32 minutes. Use physical EOF for legacy records.
- Check the C++ CP437 conversion helpers in the installed SDK probe.
- SDK revision 5 aligns saved and direct launch validation, encoding and
  local stream selection. Standalone Go overrides clear setup endpoints.
- Preserve full legacy decimal accounts and consistently project the low
  16 bits. [Check existing save keys](docs/guides/porting-6.5.md#account-and-return-compatibility)
  for callers whose numbers previously overflowed.
- Validate legacy layouts and companion identities before use. Preserve
  unchanged fields, fractional time and extensions on host updates. Refuse
  stale returns. Full Wildcat layouts check companions on both startup paths.
- C++ temporary records return owning strings. Added CP437 scalar conversions,
  DOORDROP and half-close caller tests, and wrapped DOOR.SYS fixtures.
- Skip the carrier wait when a transport cannot lower DTR.
- SDK revision 4 restores standalone Go `Config` launches with a drop path.
  Use `LaunchOverrides.Mode` for explicit `ConfigEx` launcher selection.
- Added explicit key provenance to `od_get_launch_info`. DOORDROP callers
  without a key now use the original number when available.
- Drain queued and replayed input before automatic carrier loss on an
  orderly Telnet or raw socket close.
- C++ inspected records support copy and move assignment with read-only
  accessors. The installed SDK probe checks the independent C++ revision.
- SDK revision 3 preserves 254-byte account fields and comma continuations.
  Unix discovery stops on an inaccessible preferred caller, including
  symlinks. Detailed inspection returns the path and available system error.
- Delivered buffered UTF-8 replay before Unix EOF shutdown. Added positive
  EOF policy names. Cancelled CR pairs with LF and prompt cancellation
  accepts Unicode scalars. Rebuild consumers of previous development SDKs.
- Resolved explicit Go local choices and checked known local stream
  conflicts before initialization. Made inspected fields read-only,
  distinguished original keys from account fallbacks and added full-screen
  geometry checks and named C++ canvas origins.
- Added Python selection results, session-scoped exit information, an
  SDK revision constant and GAP and Wildcat test fixtures with writeback.

- Added cursor placement that returns false when the requested position
  no longer fits. SDK revision 2 includes this API and Unix EOF policy.
- Added opt-in disconnect after Unix stdio EOF, including local inherited
  streams. Pending input is delivered before carrier-loss shutdown.
- Ranked Unix drop files before checking read access, so a denied
  preferred file cannot silently select another caller. Inspecting
  zero-padded TriBBS, CHAIN and SFDOORS ports now agrees with startup.
- Preserved original account numbers on unchanged GAP and Wildcat DOOR.SYS,
  CHAIN.TXT, SFDOORS.DAT and TRIBBS.SYS writeback.
- Fixed field alignment at legacy name boundaries. Direct and saved
  DOOR32 and TriBBS launches retain up to 35 bytes per name. Wildcat
  DOOR.SYS uses the historical 52-field layout and retains trailing
  extensions. DOOR.SYS writeback keeps the original connection.
- Accepted signed CHAIN balances and local CP437 endpoint placeholders.
  Directory search distinguishes missing paths from filesystem errors.
- Fixed plain clears after emulated color and full-window cursor bounds
  after local console resizing. Documented silent masking behavior.
- Added active source accounts and launch classification, typed transport
  inspection, sampled time budgets and colored numeric retry messages.
  Existing save IDs remain unchanged. Unix type-1 DOOR32 callers can opt
  into local classification for an inherited raw stream socket.
- Added C++ file lock move assignment and Python InvalidInput, a
  ValueError subclass. The Python caller harness supports coordinated
  replies, byte pacing and DOOR32 extension lines.
- Added cumulative SDK revision 1 and fixed installed C++ feature checks
  in mixed C and C++ builds.
- Added nonblocking file lock helpers in C++, Go, Rust and Python.
  Contention returns an empty result and filesystem errors retain their
  diagnostics.
- Added pre-draw canvas capability queries for caller and local
  output, including the classic Windows console fallback.
- Added clipped, zero-based origins for local and remote canvas
  presentation. Moving a frame leaves vacated cells to the application.
- Added optional CP437 filtering to single-character reads. Skipped
  input produces no echo and keeps the original deadline.
- Accepted DOOR32 extension lines during inspection and added an
  opt-in for empty account fields that preserves their original value.
- Extended explicit Unix local stdio classification to inherited
  non-socket descriptors, including DOOR32 type-1 connections.
- Fixed ordered DOOR.SYS discovery when the first requested layout
  differs from another allowed layout in the file.
- Added SS3 End recognition. The Unix standalone editor treats DEL as
  Backspace when configured as the terminal erase character. Remote
  DEL continues to decode as extended Delete.
- Fixed CHAIN.TXT round trips. Inspection accepts the writer's padded
  whole seconds ending in `.00`, startup preserves the full eight-character
  date and 16-bit builds convert time using long arithmetic.
- Added a retained Unicode canvas for local editors, operator consoles
  and ANSI callers. Each destination tracks its own changes and can
  use classic or indexed color.
- Added exclusive local terminal access before a session. Editors can
  poll Unicode and navigation keys, measure the viewport and restore the
  console before starting a door.
- Extended scripted caller tests with type-2 DOOR32 files, positional
  handles and decoded text alongside the raw transcript.
- Added native paths, Unix flock and Windows byte-zero locking as
  explicit choices. File-lock diagnostics preserve OS errors.
- Added Go launcher flag inspection, C++ scoped startup from a record
  and a public C++ UTF-8 scalar encoder. SDK consumers can check feature
  macros before the next release.
- Added independent physical console sizing and local and remote
  screen generation counters.
- Added literal output batches, temporary pause colors, optional inline
  pauses and on-demand selection with customizable navigation legends.
- Fit decomposed CP437 accents in display labels and allow replacement
  of unmappable characters.
- Fixed split Telnet CRLF in paged output. Call the pager finish
  operation to flush a final bare carriage return.
- Added permissive line editing and control-key character reads.
  Bounded integer prompts still validate the entire response.
- Added absolute door deadlines, custom warning and expiry text and a
  query for the effective remaining seconds and limiting source.
- Added independent control of Wildcat companions, exit-file updates,
  the initial RIP clear and Unix stdio caller classification.
- Fixed an extra line in TriBBS writeback that shifted the port, rate
  and other fields after the password.
- Exposed saved source fields in all five APIs, including the original
  baud rate, time, capabilities and local display permission.
- Added ordered drop-file discovery, explicit formats for arbitrary
  filenames and structured inspection failures in all five APIs.
- Unix now resolves the DORINFO1.DEF companion of EXITINFO.BBS
  case-insensitively and rejects ambiguous matches.
- Fixed DoorWay DOOR.SYS inspection and startup for the local port
  marker `-1` written by OpenDoors.
- Switched the session clock on Unix and Windows to monotonic time for
  input timestamps, inactivity, animation, minute accounting and session
  deadlines. Absolute BBS timestamps still use civil time.
- Added `opendoors.testing.run_door` for scripted loopback callers,
  transcript checks and simulated disconnects with any door executable.
- Added Python launcher registration for application argument parsers,
  synchronous and async namespace constructors and a C++ help synopsis.
- Added a pre-startup stream socket query for launchers that pass an
  untyped numeric handle. Explicit device and socket options are unchanged.
- Added a paging availability query with the same overnight schedule and
  exclusive closing minute as operator paging.
- Added incremental pagination of CP437 files and buffers. Doors control
  prompts, cancellation and nonstop mode between chunks.
- Added any-key and Enter pauses and numbered selection menus with page
  navigation and cancellation on plain terminals.
- Added incremental key polling with queue arrival times. Split escape
  sequences can span animation frames. Polling compares the arrival
  times of queued bytes to keep late keystrokes separate. Keys replayed
  after interrupted UTF-8 keep their timestamps. C callers can query
  the time of an ordinary event read with `od_get_input_time()`.
- Added terminal geometry with a separate paging length and the source of
  each dimension. Local queries can detect console resizes.
- Added literal output with temporary colors, automatic plain fallback and
  live queries for color and cursor support. Added caller display labels,
  CP437 text fitting and layout checks.
- Added standalone inspection and startup from saved primary text
  drop files, preserving original names and identifiers.
- Added independent file locks for shared readers and exclusive writers.
  Multiple tickets can survive disconnect and session shutdown.
- Added bounded decimal input with an optional Enter default and retry
  message. The reader rejects a whole overlong response.
- Added configurable line, character and answer prompts with silent or
  masked echo, optional newline, editing, deadlines, cancellation and
  CRLF pairing. Doors can request Unicode text or exact CP437 bytes.
- Added runtime door allowances with second precision and an optional
  warning in all five languages. Expiry has a distinct shutdown reason
  and preserves the unused BBS balance.
- Finite BBSDEV deadlines now stop a session even if the minute counter
  was extended. Expired BBSDEV and DOORDROP sessions no longer report
  withheld minutes in the exit snapshot.
- Rust and Python no longer report a missing graphics capability when
  line-oriented chat completes on a plain terminal.
- Added C++ `hooks::set_chat_filter` so a door can decline an operator
  chat request and still receive the cleanup callback.
- Fixed password fields so Delete and Backspace keep shifted characters
  masked during redraw in all five languages.
- Fixed a startup issue in C++, Go, Rust and Python where node zero
  applied local defaults to a caller supplied by an explicit drop file.
  A remote DOOR32 caller no longer inherits the host's UTF-8 locale.
- Added a shutdown snapshot and runtime silent-mode control in all five
  languages. The snapshot records the reason independently of the configured
  errorlevel and stays available after automatic shutdown.
- Fixed Unix input polling and output when a legacy drop file supplies a
  zero baud rate for an open stream. Numbered local callers on implicit
  COM0 standard I/O can still receive output after input reaches EOF.
- Unix standard-I/O sessions now send prompts through a pipe without waiting
  for a newline or an application flush. Host stdout buffering is preserved.
- Added automatic Wildcat! 3.x `USERINFO.DAT` and 4.x `SYSINFO.DAT`
  support alongside `DOOR.SYS` in all five languages. OpenDoors prefers
  `SYSINFO.DAT` when both are present and preserves its 18- or 19-line layout.
- Explicit drop-file paths now recognize `BBSDEV.DRP` and `DOORDROP.INI`
  by full filename, ignoring case. Launchers that passed a differently
  named INI file should set `DOORDROP_INI` to its absolute path.
- Native `-D`, portable `--drop` and `BBSDir` preserve long drop-file paths
  across all formats, including directory search and writeback. C doors can
  use `od_set_dropfile_path()` and `od_get_dropfile_path()` without changing
  the layout of `od_control`.
- Added explicit startup overrides in all five languages. Application overrides
  take priority over portable flags, which take priority over drop-file values,
  including DOORDROP and BBSDEV. Native C connection options retain their
  6.4.0 behavior.
- Portable `--columns` and `--rows` override the reported terminal dimensions
  independently. C doors can select `OD_OVERRIDE_COLUMNS` and `OD_OVERRIDE_ROWS`
  with `od_set_overrides()`.
- Portable `--graphics` selects `off`, `ansi`, `avatar` or `rip` for the
  session. Native `-GRAPHICS` continues to set only the ANSI default.
  OpenDoors recognizes line-terminated `RIP` entries in `DOOR.SYS` and
  initializes session timing before sending RIP setup commands.
- Added portable caller, encoding and connection options, including
  Go's new `ConfigEx`. A raw socket bypasses type-2 DOOR32.SYS Telnet handling.
  Time limits preserve unused BBS minutes on writeback.
- Local mode defaults to node 0 and accepts numbered callers. Node 0
  requests local operation, including over stdio. A remote connection
  keeps its transport and uses node 1 if the requested node is 0.
  The native C parser distinguishes `-NODE 0` from an omitted node.
- Fixed a startup failure on Unix and Windows where `/NOFOSSIL` or the
  equivalent setting could override the selected connection method with
  direct UART access. DOS and DOS32 behavior is unchanged.

## 6.4.0 - 2026-12-23

Traditional OpenDoors version 6.40.

### Compatibility

- Rebuild with the enlarged `tODInputEvent` structure. Use `GETIN_UNICODE`
  to read Unicode code points. In UTF-8 BBSDEV.DRP sessions, ordinary
  reads now return CP437 and skip unmappable characters. `GETIN_RAW`
  still returns bytes. `GETIN_UTF8` preserves bytes and key translation.
  Test `btFlags & OD_INPUT_MALFORMED` to distinguish malformed input from a
  literal U+FFFD.
- Recompile callbacks with `ODCALLBACK`. Built-in component and personality
  functions use the C calling convention on 32-bit Windows. Unix and Windows
  headers handle caller packing and reject incompatible enum sizes.
- `user_screenwidth` is now a word and `od_current_statusline` is a byte.
  `user_account_credit` exposes the separate legacy EXITINFO session credit.
  `user_credit` and `caller_credit` still select `user_net_credit`.

- Bumped the shared library ABI to 6.4. MinGW now uses byte packing for
  `tODControl` on both Windows architectures. Rebuild doors against the
  matching SDK. See [Upgrading from 6.3](docs/guides/versioning.md#upgrading-from-63-to-64).
- Install `ODoors64.dll` for the appropriate Windows toolchain and runtime.
  Existing 6.3 applications can keep using their original DLL.

### Door development

- Added `EDIT_FLAG_CP437` for CP437 Latin letters and case conversion in
  formatted fields. Greek and drawing characters are allowed in printable
  positions. Use `EDIT_FLAG_UNRESTRICTED` to accept non-C0 bytes unchanged
  in editable positions, or `EFLAG_CP437` for high bytes in multiline text.
  C++, Go, Python and Rust expose the same choices. Existing modes keep
  their original character rules.

- Added standalone UTF-8 and CP437 string and code point conversions.
  Pass a replacement byte or zero to `od_utf8_to_cp437()` to replace or
  strip characters without a mapping.

- C++20, Go, Python and Rust now offer CP437 byte events alongside
  Unicode events and wire bytes. Raw reads can recover partial UTF-8 input
  after a timeout. Standalone encoders support replacement and omission.

- Added a native C and C++ source archive for downstream packages and a
  SHA-256 manifest covering the release archives.
- Added the Rust workspace with a bundled static library, an installed SDK
  option and Hello, Vote, Ski and binary echo examples. The initial crate
  versions are `opendoors-sys 6.4.0` and `opendoors 6.4.0`.
- Added Python bindings with a native extension, type information and
  examples including SQLite trivia. The [Python reference](docs/reference/python/index.md)
  covers startup options, editable caller and system profiles, callbacks,
  terminal I/O, operators, file reservations and child processes.
- Added Go bindings with bundled and installed library modes and C++20
  headers for the desktop SDK.
  The bindings use version `6.4.0`. Go shares the native release tag and
  uses the import path `github.com/RealDeuce/OpenDoors/v6/go/opendoors`.
  Rust and Python have separate registry uploads.
- Added pkg-config metadata and Windows console targets. Reorganized
  headers, sources and example data while preserving the C examples.
  Vote supports portable shared files and Ski builds without xpdev.
- Added a cooperative Windows console frontend and a one-row personality.
  The native console uses Unicode on NT-based Windows and leaves the
  console code pages unchanged. The Windows 9x fallback requests CP437
  and continues if Windows rejects the request.
  The optional graphical operator display supports indexed bitmap frames,
  mouse input and pointer visibility. Doors can query whether local output
  uses a terminal.

### Sessions and transport

- Added read-only support for `DOORDROP.INI` 1.0. Pass the absolute filename
  with `-D` or set `DOORDROP_INI`. Doors can use the existing caller, terminal
  and session fields and retrieve the exact `USER_KEY` with `od_get_user_id()`.
- Batched raw and Telnet socket display writes. OpenDoors flushes output
  before returning to the door, invoking a callback or waiting for input.
  File display sends one line or partial line at a time. Display writes
  time out after one second without progress.
- Enabled `TCP_NODELAY` for TCP sessions. OpenDoors restores its previous
  value on normal close. Inherited raw and Telnet sockets now remain
  nonblocking on both Unix and Windows. A BBS that needs blocking I/O
  must restore it when it takes back the connection.
- Added `BBSDEV.DRP` support, stable caller identifiers, eight-bit data
  accessors, session timing, deadline-based input and cooperative file
  reservations for multi-node doors.
- Fixed shutdown under reservation contention, port cleanup and the last
  activity log entry. Preserved NUL bytes in raw input and handled Telnet
  carriage returns immediately.
- Added `od_set_telnet_binary_fallback()` and `od_get_telnet_binary()` on
  Windows and Unix-like systems to configure inherited Telnet BINARY
  directions and inspect the effective settings and their source.
- Added `od_enable_unsolicited_output()` to defer time warnings and operator
  chat and shell requests during a transfer. Session limits remain in force.
- Added `od_reset_inactivity()` so a door can restart the caller's inactivity
  interval before restoring inactivity checks after a long operation.
- Added `od_send()` for resumable remote output with a per-call timeout and
  an input byte count. Existing display APIs and DLL ordinals are unchanged.
- Fixed unlimited `BBSDEV.DRP` sessions appearing expired to doors. OpenDoors
  keeps `user_timelimit` at 32,767 minutes until a shorter limit is applied.
- Fixed a Windows shutdown race that could dispatch keyboard accelerators
  after the operator window had closed.

### DOS

- Added an Open Watcom 32-bit flat-model DOS platform with separate register-
  and stack-convention libraries.
- Added DOS/32A- and DOS/4GW-tested runtime, ABI, personality, and FOSSIL
  coverage, including DPMI-buffered block calls with byte-call fallback.
- Added a DOS32 release SDK containing both libraries and native DOS/32A LX
  register-convention examples with the extender embedded.

### Verification

- Added public acceptance tests, stricter unit coverage checks and expanded
  the C API reference. Desktop acceptance tests now check control block
  sizes and field offsets against the 6.4 ABI.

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
