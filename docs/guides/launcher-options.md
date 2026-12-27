# Passing a caller and connection to a door

Use the portable command line in C++ `parse_args`, Go `ConfigEx.RegisterFlags`,
Rust `args` or `parse_args`, and Python `Door.from_args` or `AsyncDoor.from_args`.
The [native C parser](../reference/api/od_parse_cmd_line.md) uses the spellings
in the second column and retains its 6.4.0 precedence. The new portable options
and override APIs target 6.5.0. Use an SDK built from the matching source.
Pass each value as a separate argument and quote text containing spaces in the shell.

| Portable option | C option | Effect |
| --- | --- | --- |
| `--username NAME` | `-USERNAME` | Caller name, up to 35 CP437 bytes. |
| `--time-left MINUTES` | `-TIMELEFT` | Remaining time limit, 0 through 32767 minutes. The separate `--time` cap still applies. |
| `--security LEVEL` | `-SECURITY` | Caller access level, 0 through 65535. |
| `--location TEXT` | `-LOCATION` | Caller location, up to 25 CP437 bytes. |
| `--columns COUNT` | — | Terminal width in columns, 1 through 65535. |
| `--rows COUNT` | — | Terminal height in rows, 1 through 65535. |
| `--graphics MODE` | `-GRAPHICS 1\|0` | Portable parsers select a [graphics mode](#graphics-modes). The native C option controls ANSI alone. |
| `--bbs-name NAME` | `-BBSNAME` | System name, up to 39 CP437 bytes. |
| `--handle ID` | `-HANDLE` | Borrow an open duplex Unix descriptor or Windows serial handle. |
| `--socket ID` | `-SOCKET` | Adopt a connected raw socket. OpenDoors closes it at shutdown. |
| `--cp437-utf8` | `-CP437UTF8` | Select UTF-8 for the terminal. Caller overrides still use CP437 field limits. |

## Terminal dimensions

Use `--columns 132 --rows 43` to report a 132×43 terminal. Each option
works independently. For example, if the BBS reports 80×25, passing only
`--columns 100` gives the door 100×25. An application override of 40 rows
then gives it 100×40. OpenDoors applies these values before setting up
the [session screen](terminal-screen.md). The local display still has
its own size limits.

Each dimension is also independent on writeback. If `DOOR.SYS` says
30 rows and the launcher passes `--rows 43`, the door starts with 43 rows.
OpenDoors writes 30 back unless the application changes the row count
during the session. Changing only the width leaves that rule intact.

Use the `columns` and `rows` override fields in C++, Rust and Python, or
`Columns` and `Rows` in Go. The native C parser has no dimension switches.
To override the width in C while keeping the BBS row count, use the
following before initialization.

```c
od_control.user_screenwidth = 132;
if(!od_set_overrides(OD_OVERRIDE_COLUMNS))
   return 1;
```

## Graphics modes

`--graphics` accepts exactly four lowercase values. Omit the option to
keep the graphics capabilities selected during normal startup.

| Mode | ANSI | AVATAR | RIP |
| --- | --- | --- | --- |
| `off` | No | No | No |
| `ansi` | Yes | No | No |
| `avatar` | Yes | Yes | No |
| `rip` | Yes | No | Yes |

For example, `--graphics ansi` disables AVATAR and RIP even if the BBS
reports them. `off` leaves character encoding and eight-bit capability
unchanged. An override applies for the session. If the door later changes
any of the three flags, normal writeback rules apply to the resulting mode.

To select AVATAR in code, set the graphics override to `graphics_mode::avatar`
in C++, `GraphicsAvatar` in Go, `GraphicsMode::Avatar` in Rust or
`GraphicsMode.AVATAR` in Python. In C, set the three flags before taking
the override snapshot.

```c
od_control.user_ansi = TRUE;
od_control.user_avatar = TRUE;
od_control.user_rip = FALSE;
if(!od_set_overrides(OD_OVERRIDE_GRAPHICS))
   return 1;
```

The historical [C parser](../reference/api/od_parse_cmd_line.md#graphics-value)
sets only the ANSI default. A drop file can replace that default.

## Selecting a caller file

Pass `--drop /bbs/node3/BBSDEV.DRP` or `--drop /bbs/node3/DOORDROP.INI`
to select the file directly. The native C spelling is `-D`. Both absolute
and relative paths work. OpenDoors compares the entire filename without
regard to case. Supply the actual spelling on case-sensitive filesystems.
Neither format participates in automatic directory searches.

The extension alone never selects either format. If a launcher uses a name
such as `node3.ini`, set `DOORDROP_INI` to the absolute path. For a BBSDEV
record with another name, use `BBSDEV_DRP`. Both records are read-only.

The BBS can pass long file or directory paths directly through `--drop`
or native `-D`. The 59-byte limit applies only to direct writes to the legacy
[`od_control.info_path`](../reference/control/connection.md#info_path) array.

If a C door needs to insist on a different path, call
[`od_set_dropfile_path()`](../reference/api/od_set_dropfile_path.md) followed by
[`od_set_overrides(OD_OVERRIDE_DROP)`](../reference/api/od_set_overrides.md)
before initialization. The setter alone supplies an ordinary default.
In the other languages use the drop-file field of the application overrides below.

### Wildcat companion files

Pass `DOOR.SYS` as usual, for example `--drop /bbs/node2/door.sys`.
On both direct and saved startup, OpenDoors looks beside a complete
Wildcat-style `DOOR.SYS` (52 logical fields or more), including for COM0.
Short GAP records, DoorWay and other primary formats skip this step.
Inspection reads only the primary. A full layout cannot establish which BBS
wrote it. Disable companion discovery when the launcher places unrelated
files in the same directory. Neither companion can start a session alone.

**Check save keys before upgrading.** An alias of `Alias` in the primary
can become `TheBoss` from USERINFO.DAT. Even a case change from `Ada` to
`ADA` can select a different name-based save. SYSINFO.DAT can change the
graphics mode. To keep using the primary alone, [disable companion discovery](#startup-policy)
before opening the door. OpenDoors never migrates application records.

For a named DOOR.SYS or saved record, use [od_check_wildcat](../reference/api/od_check_wildcat.md)
in C. Binding builders check known files automatically. Errors surface as
C++ `drop_error`, Go `*DropError`, Rust `Error::DropFile` or Python
`DropFileError`. Inspect the path and system error. A directory search,
native configuration or file change can still cause a later fatal startup
error. A saved record contains the primary alone.

| Companion | Values it supplies |
| --- | --- |
| Wildcat! 4.x `SYSINFO.DAT` (18 or 19 lines) | BBS name, line rate, ANSI and RIP flags, error correction, minutes remaining and current conference |
| Wildcat! 3.x `USERINFO.DAT` (18 lines) | Caller name and alias, line rate, ANSI flag, error correction, minutes remaining, current conference, files and kilobytes downloaded |

Unix accepts a unique case-insensitive spelling of each filename.
OpenDoors checks `SYSINFO.DAT` first because Wildcat! 4.x can also generate
a compatibility `USERINFO.DAT`. Only an absent file allows fallback.
If both are absent, ordinary `DOOR.SYS` rules apply.

The node, location and numeric security level come from `DOOR.SYS`.
Explicit overrides apply after the companion is read. All bindings still
report the primary format.

An incomplete required layout, invalid graphics flag, ambiguous filename
or conflicting USERINFO caller stops startup before overlay or writeback.
SYSINFO has no caller name to compare. Keep node directories private. See [Wildcat writeback](../reference/api/od_exit.md#wildcat-writeback).

## Startup policy

Set these switches before opening the session. C uses the
[disable mask](../reference/constants/session.md#dis_wildcat).
C++ uses `fields::disable` with `disabled_features`. Go combines flags
in `Setup.BeforeInit` with `s.Options.Disabled |= ...`. Rust uses builder
methods and Python accepts the same names as keyword arguments.

| C bit | C++ feature | Go flag | Rust method | Python keyword |
| --- | --- | --- | --- | --- |
| [`DIS_WILDCAT`](../reference/constants/session.md#dis_wildcat) | `wildcat` | `DisableWildcat` | [`wildcat_companions(false)`](../reference/rust/DoorBuilder-wildcat_companions.md) | `wildcat_companions=False` |
| [`DIS_WRITEBACK`](../reference/constants/session.md#dis_writeback) | `writeback` | `DisableWriteback` | [`drop_file_writeback(false)`](../reference/rust/DoorBuilder-drop_file_writeback.md) | `drop_file_writeback=False` |
| [`DIS_RIP_CLEAR`](../reference/constants/session.md#dis_rip_clear) | `rip_clear` | `DisableRIPClear` | [`initial_rip_clear(false)`](../reference/rust/DoorBuilder-initial_rip_clear.md) | `initial_rip_clear=False` |
| [`OD_EOF_DISCONNECT`](../reference/constants/session.md#od_eof_disconnect) | `eof_policy::disconnect` | `EOFDisconnect` | [`eof_policy(EofPolicy::Disconnect)`](../reference/rust/DoorBuilder-eof_policy.md) | `eof_policy=EofPolicy.DISCONNECT` |
| [`DIS_REMOTE_STDIO`](../reference/constants/session.md#dis_remote_stdio) | `remote_stdio` | `DisableRemoteStdio` | [`local_stdio(true)`](../reference/rust/DoorBuilder-local_stdio.md) | `local_stdio=True` |

For example, a Unix door with a legacy numbered port in its caller
record can retain the stdio connection and own exit updates.

```rust
let door = opendoors::Door::builder()
    .drop_file("TRIBBS.SYS")
    .local_stdio(true)
    .drop_file_writeback(false)
    .init()?;
```

Use this option only when the application already knows the stream
is local. A zero rate alone can mean an unknown stream speed.
The reservation uses local identity even on a numbered node. Input
continues over the pipe. Local sessions normally stay active after EOF.
Add [`eof_policy(EofPolicy::Disconnect)`](../reference/rust/DoorBuilder-eof_policy.md)
to end the session after the final queued key, including a byte held for UTF-8 replay. Use `EofPolicy::ConnectionDefault` to restore the default. This works independently
of carrier detection. Without local classification, a numbered Unix port
normally disconnects on EOF when carrier detection is enabled.

For a DOOR32 type-1 caller on Unix, the same option retains the
inherited descriptor for I/O. A raw stream socket supplied by the
type-1 record is allowed. The launcher owns the descriptor and OpenDoors
leaves it open at shutdown. Telnet, explicit socket overrides and forced
COM ports are incompatible. A redirected stdin remains ordinary standard I/O.

## Inspecting a caller

Applications can inspect a launcher record before deciding whether to
start a session. Pass an explicit path to DOOR32.SYS, BBSDEV.DRP,
DOORDROP.INI, DORINFOx.DEF, CHAIN.TXT, SFDOORS.DAT (including SFMAIN,
SFFILE, SFMESS and SFSYSOP), CALLINFO.BBS, TRIBBS.SYS or DOOR.SYS. Recognition uses the entire filename, ignoring ASCII case.
An optional expected format rejects a mismatch. Pass a directory to search
that directory alone. Inspection requires exactly one matching filename.
For example, when both BBSDEV.DRP and DOOR32.SYS exist, request DOOR32
to select only that format. Two different spellings of DOOR32.SYS on
a case-sensitive filesystem still count as two matches. The result gives
the selected path. Inspection does not consult the environment, use
modification times or take ownership of any connection.

| Language | Inspect | Start from the result |
| --- | --- | --- |
| C | [od_inspect_dropfile](../reference/api/od_inspect_dropfile.md) | [od_init_from](../reference/api/od_init_from.md) |
| C++ | [drop_record](../reference/cpp/drop_record.md) | [open_from](../reference/cpp/door_builder-open_from.md) |
| Go | [InspectDropFile](../reference/go/InspectDropFile.md) | `ConfigEx.Record` |
| Rust | [DropRecord::inspect](../reference/rust/DropRecord-inspect.md) | [drop_record](../reference/rust/DoorBuilder-drop_record.md) |
| Python | [DropRecord.inspect](../reference/python/types.md#droprecord) | `Door(record=record)` |

### Validate before opening

DOOR32 inspection validates the first eleven lines. Trailing lines
must still fit the text reader's limits of 64 lines and 254 bytes per
line. By default the account must be a decimal number. Opting in permits
only an empty field as an alternative. The original ID and number stay
empty, distinct from `"0"`. The legacy session projects both to numeric zero.

Check the source before admitting a caller if the game requires a
stable identity. Use the option only with launchers that leave line
five empty. These examples read a known DOOR32 file.

| Language | Accept a blank account |
| --- | --- |
| C | Combine the read mode with [the blank-account flag](../reference/constants/session.md#od_drop_allow_blank_account). |
| C++ | `drop_record::read(path, drop_format::door32, {.allow_blank_account = true})` |
| Go | `od.DropOptions{AllowBlankAccount: true}.Read(path, od.DropDoor32)` |
| Rust | `DropOptions::default().allow_blank_account(true).read(path, DropFileFormat::Door32)?` |
| Python | `DropRecord.read(path, DropFileFormat.DOOR32, allow_blank_account=True)` |

Use [the C accessor](../reference/api/od_get_dropfile_source.md),
`record.source()` in C++, Rust or Python, or
[record.Source()](../reference/go/DropRecord-Source.md) in Go. For
example, Golf can validate a DOOR32 rate before the Unix transport
selects its polling settings. BBSDEV line 19 is a separate permission.
Check for an explicit denial even when the field is optional.

```cpp
auto saved = caller.source();
if (saved.baud && *saved.baud == "0") check_zero_rate_policy();
if (saved.local_display == false) disable_local_preview();
```

Startup uses the same read-only record. See [all source fields](../reference/types.md#toddropsource)
for the original units and representations.

### DOOR32 minute syntax

Line 9 holds whole minutes from `-32768` through `32767`. OpenDoors accepts
one or more decimal digits with an optional minus sign immediately before
the first digit. Spaces and horizontal tabs may surround the entire value.
A nonpositive balance follows normal timeout policy.

| Line 9 (quoted, with `\t` denoting a tab) | Result |
| --- | --- |
| `"\t-3 "` | Accepted as −3 minutes |
| `" 0045\t"` | Accepted as 45 minutes |
| `"+3"`, `"- 3"`, `"3.0"`, `""` | Invalid syntax |
| `"-32769"`, `"32768"` | Outside the supported range |

The optional blank account on line 5 has no effect on these rules.

### Choosing a format

Search ranks recognized filenames by the first matching format.
GAP, Wildcat and DoorWay share DOOR.SYS. The first of those formats
in the list ranks the filename. The parsed layout can match any
requested format. For example, requesting GAP then Wildcat accepts
a Wildcat file. Requesting only GAP rejects it. A duplicate at the
winning rank, malformed record or read error stops the search. An explicit read accepts any
basename and validates the requested layout. A nonstandard DORINFO
filename supplies no node.

| Language | Explicit format | Ordered discovery |
| --- | --- | --- |
| C | [OD_DROP_READ](../reference/api/od_inspect_dropfile_ex.md) | [`OD_DROP_SEARCH`](../reference/constants/session.md#od_drop_search) |
| C++ | `drop_record::read` | `drop_record::find` |
| Go | [ReadDropFile](../reference/go/ReadDropFile.md) | [FindDropFile](../reference/go/FindDropFile.md) |
| Rust | [DropRecord::read](../reference/rust/DropRecord-read.md) | [DropRecord::find](../reference/rust/DropRecord-find.md) |
| Python | `DropRecord.read` | `DropRecord.find` |

For new save data, namespace identities by BBS, format and key kind.
Prefer an explicit source key, otherwise use the complete account text.
Define a separate policy for a missing account. Decide deliberately whether
leading zeros are significant. Keep legacy saves addressable during migration.
Current user name bytes reflect normalization and later edits. Inspect the
record before startup for original spelling.

A winning directory entry that cannot be opened, even a dangling symlink,
reports an I/O failure. Only retry discovery for a missing match.
[Detailed inspection](../reference/api/od_inspect_dropfile_detailed.md)
returns the selected path and system error when available.


DOOR32 supplies the original decimal account number as both ID and number.
BBSDEV supplies an opaque UTF-8 ID and a single caller name. DOORDROP
can supply both a key and a number. Missing strings are empty. The file
encoding describes names, independently of the terminal's encoding.
The original DOOR32 number can reach 2147483647. The historical 16-bit
number, formatted name and [session ID](../reference/api/od_get_user_id.md)
remain available after startup. [Active source identity](../reference/api/od_get_launch_info_ex.md)
also gives the original number without a second read. For example,
`65578` projects to 42. Keep the existing save key unless migrating data.

Before startup, use [typed transport inspection](../reference/api/od_get_dropfile_transport.md)
to read an inherited handle and reported baud independently. Each can
be zero. A local endpoint is only a placeholder. The transport token
identifies the launcher's declared method, independent of whether an
inherited descriptor happens to be a socket.

The inspected path wins over other file choices. A door may
override the connection, node or other session values as usual. Keep
the inherited connection valid until initialization. A successful
inspection cannot guarantee that the endpoint will still be available.

DORINFO suffixes 0 through 9 and A through Z indicate nodes 0 through 35.
A fixed `DORINFO1.DEF` can accompany another configured node.
OpenDoors accepts a complete COM port number with optional colon, including
lowercase, zero padding, leading spaces or an explicit plus before the digits.
DOOR.SYS contents distinguish DoorWay, GAP and Wildcat layouts. DoorWay
ports `0` and `-1` both designate local callers. Unchanged ports keep
their spelling. Direct and saved legacy text launches accept up to 64
physical lines of 254 bytes each. An invalid selected file can end native
startup, including a truncated local DOOR32. Inspect first to report errors.
The readers check the layout and the caller, connection and numeric
fields used for admission. Some optional fields remain unchecked. Inspection uses only the selected primary file. Use ordinary
startup for binary EXITINFO.BBS and custom formats. Saved startup checks
for Wildcat companions at launch. Keep a writable primary available and
unchanged through shutdown for [host updates](../reference/api/od_exit.md#host-updates).

## Precedence and lifetime

1. Explicit application overrides take priority regardless of parsing order.
2. A portable argument overrides the corresponding file, environment or default
   value. This includes `--node` during discovery and play, and `--drop` over
   `BBSDEV_DRP` and `DOORDROP_INI`. `--local` skips file discovery.
3. Other fields retain normal initialization behavior, including the BBS
   caller record, configuration, environment and application defaults.

| Language | How to request an explicit override |
| --- | --- |
| C | Set fields and call [`od_set_overrides`](../reference/api/od_set_overrides.md) before initialization. |
| C++ | Pass `launch_overrides` to [`door_builder::overrides`](../reference/cpp/door_builder-overrides.md). |
| Go | Set [`ConfigEx.Overrides`](../reference/go/index.md#configex). The original `Config.RegisterFlags` still writes ordinary defaults. |
| Rust | Pass `LaunchOverrides` to [`DoorBuilder::overrides`](../reference/rust/DoorBuilder-overrides.md). |
| Python | Pass [`LaunchOverrides`](../reference/python/types.md#launchoverrides) as `overrides=` to a constructor or `from_args`. |

The path, local mode, node selection, connection and protocol setup take effect
during initialization. Editing the control record later cannot reopen the
connection or repeat discovery. Use the runtime APIs for supported changes
to the caller, graphics and remaining time. Startup values apply once.

`--time-left` can shorten a BBS balance. The earlier of the BBS deadline,
remaining balance, requested limit and any door cap applies. A shorter limit
leaves unused minutes with the BBS. For example, with 45 minutes on file
and `--time-left 20`, the door starts at 20. After five minutes the door
shows 15 and writes back 40 on formats that report time. Other overrides
are session-only. If the application changes a field during play, the
format's normal writeback rules apply to the changed value.

## Local mode and node numbers

Local callers can use any node from 0 through 65535. If no source supplies
a node, OpenDoors defaults to 0 for local mode and 1 otherwise.

With `--node 0 --drop PATH` the file determines the connection. The
portable bindings leave encoding selection to the file and explicit
options. For example, a remote DOOR32 caller still defaults to CP437
when the door runs under a UTF-8 Unix locale.

Node 0 requests local operation. Standard input and output (stdio) can
serve a local caller. If the selected connection requires a remote node,
OpenDoors uses node 1 and keeps the connection. This applies to command-line
arguments, application overrides and drop files. An explicit `--local`
still conflicts with `--socket` or `--handle`.

| Arguments | Result |
| --- | --- |
| `--local` | Local mode, normally node 0. |
| `--local --node 3` | Local mode on node 3. |
| `--node 0` | Local mode on node 0. |
| `--drop door32.sys` | A local caller on BBS node 3 keeps node 3. |
| `--node 0 --drop door32.sys` | Load the caller. Use node 0 for local and node 1 for remote. |
| `--node 0 --socket 7` | Start on node 1 using raw socket 7. |
| `--handle 7 --node 0` | Start on node 1 using device handle 7. |

For Go, `Config.Node` still uses zero for an omitted number. Use
`ConfigEx.Overrides.Node = new(uint16)` for an explicit zero.

## Inherited connections

A launcher that passes a raw connected socket as descriptor 7 can run

```sh
./vote --drop door32.sys --socket 7
```

The child must actually inherit the connection. Only use identifiers from a
trusted launcher. Give OpenDoors a dedicated socket with no other owner in
the door process. Supply one connection option and a positive decimal ID.
Unix stream handles must be below 1024. Unix socket IDs can use the full
positive signed 32-bit range. Windows IDs must fit the process pointer width
and cannot be the all-ones invalid handle. Omit `--local` for remote callers.

OpenDoors still reads the caller, security, time and terminal information
from the file, including DOORDROP.INI and BBSDEV.DRP. The explicit connection
takes priority over local, serial, socket and Telnet entries. With `--socket`,
a type-2 `DOOR32.SYS` supplies caller data without starting Telnet negotiation
or escaping data bytes. Omit the override to retain the file's normal Telnet
handling. A raw socket must already carry the byte stream expected by the door.

Normal file discovery still runs. With an inherited connection and no file
requested or found, the door can use the supplied caller information alone.

## Local example

```sh
./vote --local --username "Grace Hopper" --location "New York" \\
  --bbs-name "Test BBS" --security 50 --time-left 45 --time 15 --graphics ansi
```

The caller has a 45-minute balance. The door starts with 15 minutes available.
