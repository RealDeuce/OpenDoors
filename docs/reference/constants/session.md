# Session and connection

These constants identify the parsed door-information format, active
communications implementation, flow-control policy, paging policy, disabled
automatic behavior, and BBS event status. Fields which report a selected mode
are normally read after initialization; configuration fields must be set before
initialization unless their individual reference permits a run-time change.

## Drop-file inspection

### `OD_DROP_DETECT`

Detect by name or search a directory, subject to one format filter.

### `OD_DROP_READ`

Parse a specified format at an arbitrary path.

### `OD_DROP_SEARCH`

Search a directory in application preference order.

### `OD_DROP_ALLOW_BLANK_ACCOUNT`

Combine with any inspection mode to accept a blank DOOR32 account field.
The original number and ID remain empty. Other validation still applies.

### `OD_WRITEBACK_OK`

No drop-file failure was reported. This includes skipped updates.

### `OD_WRITEBACK_STALE`

The primary or companion changed or disappeared. OpenDoors refused the update.

### `OD_WRITEBACK_IO`

Other failure while opening, preparing or returning a host file. See
[writeback diagnostics](../api/od_get_writeback_info.md).

### `OD_DROP_OK`

Inspection succeeded.

### `OD_DROP_MISSING`

No matching record was found.

### `OD_DROP_AMBIGUOUS`

Several candidates match the selected preference.

### `OD_DROP_MISMATCH`

The detected format differs from the requested one.

### `OD_DROP_INVALID`

A field, record or argument is invalid.

### `OD_DROP_IO`

The selected path could not be opened or read, or storage was unavailable.

## Startup overrides

Combine these flags with bitwise OR for
[`od_set_overrides()`](../api/od_set_overrides.md). Field names refer to
[`od_control`](../control/index.md).

### `OD_OVERRIDE_USERNAME`

Use [`user_name`](../control/caller.md#user_name) as the caller name.

### `OD_OVERRIDE_LOCATION`

Use [`user_location`](../control/caller.md#user_location) as the caller location.

### `OD_OVERRIDE_BBSNAME`

Use [`system_name`](../control/caller.md#system_name) as the BBS name.

### `OD_OVERRIDE_SECURITY`

Use [`user_security`](../control/caller.md#user_security), including level zero.

### `OD_OVERRIDE_COLUMNS`

Use [`user_screenwidth`](../control/caller.md#user_screenwidth) for the terminal width, 1 through 65535 columns.

### `OD_OVERRIDE_ROWS`

Use [`user_screen_length`](../control/caller.md#user_screen_length) for the terminal height, 1 through 65535 rows.

### `OD_OVERRIDE_GRAPHICS`

Capture [`user_ansi`](../control/caller.md#user_ansi),
[`user_avatar`](../control/caller.md#user_avatar) and
[`user_rip`](../control/caller.md#user_rip) together. Set all three before
calling [`od_set_overrides()`](../api/od_set_overrides.md). See the
[graphics mode table](../../guides/launcher-options.md#graphics-modes).

### `OD_OVERRIDE_TIMELEFT`

Limit the remaining balance to [`user_timelimit`](../control/caller.md#user_timelimit) minutes. With no file this sets the initial balance.

### `OD_OVERRIDE_TIME`

Set the door cap from [`od_maxtime`](../control/customization.md#od_maxtime) in minutes. Zero removes the door cap.

### `OD_OVERRIDE_NODE`

Use [`od_node`](../control/connection.md#od_node) for discovery and the session, including when the file names a different node.

### `OD_OVERRIDE_SILENT`

Request the presentation mode in [`od_silent_mode`](../control/runtime.md#od_silent_mode).

### `OD_OVERRIDE_ENCODING`

Use [`od_cp437_to_utf8_out`](../control/connection.md#od_cp437_to_utf8_out) for both terminal input and output.

### `OD_OVERRIDE_DROP`

Use the path set by [`od_set_dropfile_path()`](../api/od_set_dropfile_path.md) or [`info_path`](../control/connection.md#info_path) in preference to environment discovery.

### `OD_OVERRIDE_CONNECTION`

Use [`od_open_handle`](../control/connection.md#od_open_handle) and [`od_use_socket`](../control/connection.md#od_use_socket) on Unix or Windows. A true socket flag selects a raw socket. A false flag selects a borrowed device handle.

### `OD_OVERRIDE_LOCAL`

Run locally. The default node is zero. An explicit path may supply a local caller record.

## Canvas destinations and capabilities

### `OD_CANVAS_AVAILABLE`

A successful canvas query sets this bit even for classic CP437 output.
Use it only in query results.

### `OD_CANVAS_BMP_ONLY`

The classic Windows console can show single-cell Unicode characters in
the basic multilingual plane. This result bit replaces the UTF-8 bit.

### `OD_CANVAS_REMOTE`

Target the session caller. See [od_canvas_present](../api/od_canvas_present.md).

### `OD_CANVAS_UTF8`

Send Unicode scalars in UTF-8. See [od_canvas_present](../api/od_canvas_present.md).

### `OD_CANVAS_WIDE`

Allow two-cell characters with UTF-8. See [od_canvas_present](../api/od_canvas_present.md).

### `OD_CANVAS_INDEXED`

Use 256-color foreground and background indices. See [od_canvas_present](../api/od_canvas_present.md).

## File locking strategies

### `OD_LOCK_PORTABLE`

Select the historical OpenDoors byte ranges in [od_lock_file_ex](../api/od_lock_file_ex.md).

### `OD_LOCK_NATIVE`

Select Unix `flock` or a Windows shared or exclusive first byte in
[od_lock_file_ex](../api/od_lock_file_ex.md).

## Effective time

[Compare active time limits](../api/od_effective_time.md) before deciding
whether to start another round.

### `OD_TIME_ERROR`

Invalid destination or inactive session.

### `OD_TIME_UNLIMITED`

No active time limit.

### `OD_TIME_BBS`

The BBS minute balance.

### `OD_TIME_STARTUP`

The live minute balance while a startup cap withholds time.

### `OD_TIME_HOST`

The DOORDROP seconds allowance or BBSDEV cutoff. A host deadline
more than 4,294,967,295 seconds away reports that maximum duration when
no shorter limit applies. The actual host timestamp remains unchanged.

### `OD_TIME_DOOR`

The relative allowance or absolute session deadline set at runtime.

## Shutdown reasons

The `reason` field of [`tODExitInfo`](../types.md#todexitinfo) identifies
what initiated shutdown. A configured errorlevel can have a different value.

### `OD_EXIT_EXPLICIT`

The application requested shutdown, including normal binding cleanup.

### `OD_EXIT_CARRIER_LOST`

The kernel detected that the caller disconnected.

### `OD_EXIT_HANGUP`

The operator requested a hangup.

### `OD_EXIT_TIME_EXPIRED`

The caller ran out of session time.

### `OD_EXIT_INACTIVITY`

The caller exceeded the inactivity limit.

### `OD_EXIT_RETURN_TO_BBS`

The operator requested a return to the BBS.

### `OD_EXIT_DOOR_LIMIT`

The [runtime door allowance](../api/od_set_door_time_limit.md) expired.
The BBS balance may still be positive.

## Door-information formats

[`od_control.od_info_type`](../control/connection.md#od_info_type) is set to one
of the following values after OpenDoors selects and parses a drop file. Test the
constant before using a field available only from a particular format. Do not
assign a value merely to make format-specific caller fields appear valid.

### `DORINFO1`

The selected file is a `DORINFO?.DEF` record in the commonly implemented
RBBS/QuickBBS family. The question mark represents the node number. OpenDoors
uses [`od_node`](../control/connection.md#od_node) and its search rules to find
the appropriate numbered file.

### `EXITINFO`

The selected data is the normal QuickBBS 2.6-era `EXITINFO.BBS` representation,
used with its related `DORINFO?.DEF` information. Only fields actually present
in that representation are meaningful.

### `RA1EXITINFO`

The selected file is the extended RemoteAccess 1.x `EXITINFO.BBS` format.
OpenDoors exposes its additional caller, menu, event, and EMSI data through the
corresponding normalized control fields.

### `CHAINTXT`

The selected file is `CHAIN.TXT`, traditionally produced by WWIV-family
systems. Line 8 holds up to eight date characters. Line 16 holds seconds.
Inspection accepts integer seconds and the writer's space-padded form
with a `.00` suffix. The [source record](../api/od_get_dropfile_source.md)
preserves the original text. Startup uses whole minutes and writeback
converts them back to seconds.

### `SFDOORSDAT`

The selected file is `SFDOORS.DAT`, used by Spitfire and compatible systems.
Node and caller information are normalized where supplied.

### `CALLINFO`

The selected file is `CALLINFO.BBS`, associated with older Wildcat! systems.
This format identifier does not select the Wildcat local personality.

### `DOORSYS_GAP`

The selected file is a GAP/PCBoard-style `DOOR.SYS`. Several BBS packages emit
compatible line-oriented records. OpenDoors parses the known layout rather than
identifying the exact BBS product.

### `DOORSYS_DRWY`

The selected file is the DoorWay-style `DOOR.SYS` representation. Despite the
shared filename, it has different field semantics from the GAP/PCBoard layout.

### `QBBS275EXITINFO`

The selected file is a QuickBBS 2.75-or-later `EXITINFO.BBS`. This constant
distinguishes its extended representation from `EXITINFO` and the RemoteAccess
formats.

### `CUSTOM`

The selected file was parsed using the application's custom door-information
definition configured through the built-in configuration component. The values
available are exactly those mapped by that definition. See
[Custom door-information formats](../../guides/door-information-formats.md).

### `DOORSYS_WILDCAT`

The selected file is a Wildcat! 3.x-style `DOOR.SYS`. The identifier concerns
the drop-file layout and is independent of the active personality or terminal
type.

### `RA2EXITINFO`

The selected file is a RemoteAccess 2.x `EXITINFO.BBS`. Its version-specific
fields are normalized into the current `user_*`, `event_*`, and related
members.

### `TRIBBSSYS`

The selected file is `TRIBBS.SYS`. OpenDoors reads the supported TriBBS session
information from this format.

### `DOOR32SYS`

The selected file is `DOOR32.SYS`, the modern line-oriented handoff which can
describe local operation or an inherited socket/handle session. Confirm
[`od_use_socket`](../control/connection.md#od_use_socket) and
[`od_open_handle`](../control/connection.md#od_open_handle) rather than treating
the connection number as a DOS COM port.

### `BBSDEVDRP`

The selected file is a version 1 `BBSDEV.DRP` record. OpenDoors reads it
by explicit filename or the absolute path in `BBSDEV_DRP`, validates the
UTF-8 record, and treats the file as read-only. See the
[BBSDEV.DRP specification](https://github.com/RealDeuce/bbsdev.drp).

The format's alias is copied to both
[`od_control.user_name`](../control/caller.md#user_name) and
[`od_control.user_handle`](../control/caller.md#user_handle). Its opaque user
key is available through [`od_get_user_id()`](../api/od_get_user_id.md).
OpenDoors accepts the `IBM437` and `UTF-8` terminal encodings it can represent
faithfully; other registered character sets are rejected as unsupported.
The communication type determines whether the session is local or uses an
inherited raw socket, standard-I/O descriptor, serial descriptor, Windows
serial handle, UART, or FOSSIL connection when that method is supported on the
current platform.

### `DOORDROPINI`

OpenDoors read a [DOORDROP.INI 1.0](https://github.com/SynchronetBBS/sbbs/blob/master/docs/doordrop_ini.md)
launcher file. The file is read-only. See [launch options and field mappings](../control/connection.md#doordropini-sessions).

### `NO_DOOR_FILE`

No door-information file was selected. This is the expected result in an
explicit local or application-supplied session, but normally indicates a setup
problem when the BBS was meant to provide caller data. Inspect [`info_path`](../control/connection.md#info_path), the
working directory, command-line options, and `DIS_INFOFILE`.

## Communication methods

[`od_control.od_com_method`](../control/connection.md#od_com_method) selects or
reports the I/O implementation. Availability is platform dependent.

### `COM_FOSSIL`

Use a DOS FOSSIL driver. The driver owns the serial hardware interface and
OpenDoors calls its interrupt API for input, output, carrier, and line setup.
On DOS32, block operations use a DPMI conventional-memory transfer buffer when
possible and fall back to byte operations when necessary; application buffers
are not required to reside below one megabyte.

The FOSSIL driver must already be installed by the BBS or system setup.
Selecting the constant does not load one.

### `COM_INTERNAL`

Use OpenDoors' direct internal UART implementation. This DOS and DOS32 path
requires correct port address, IRQ, buffer, FIFO, and flow-control settings.
On DOS32, OpenDoors installs a protected-mode interrupt handler through the DOS
extender. This is not a synonym for an operating system serial API.

### `COM_WIN32`

Use the Windows serial communications implementation. The active object is a
Windows communications handle. OpenDoors either opens the selected `COMn`
device itself or uses [`od_open_handle`](../control/connection.md#od_open_handle) when the launcher supplies an existing
handle. It closes handles it opens itself; it does not close a caller-supplied
handle when the communications object is closed.

### `COM_DOOR32`

Use the Windows `DOOR32.DLL` interface. OpenDoors loads that DLL, resolves its
initialize, shutdown, read, write, available-event, and offline-event entry
points, and uses those callbacks for communications. This is distinct from the
socket method selected by [`od_use_socket`](../control/connection.md#od_use_socket).

### `COM_SOCKET`

Use a connected socket as the remote byte stream. Carrier state follows socket
connection state. Physical modem settings such as IRQ and FIFO trigger do not
apply. For compatibility with disconnect code written for modems,
[`od_set_dtr(FALSE)`](../api/od_set_dtr.md) closes the socket; raising DTR is
unsupported for this method.

### `COM_STDIO`

Use standard input and standard output as the remote byte stream. This is
useful for launchers which connect a session through pipes or a terminal-like
process interface. The local OpenDoors presentation and the remote standard
streams remain conceptually separate.

## Flow-control methods

[`od_control.od_com_flow_control`](../control/connection.md#od_com_flow_control)
uses one of these values when the active serial implementation supports the
choice. Socket, standard-stream, and local sessions do not use UART flow
control.

### `COM_DEFAULT_FLOW`

Do not override the communication implementation's default flow-control
policy. The DOS FOSSIL and internal-UART implementations choose RTS/CTS as
their default. The Win32 serial implementation leaves the existing DCB
flow-control settings unchanged when the default is selected.

### `COM_RTSCTS_FLOW`

Request RTS/CTS hardware flow control. Both the UART/driver and modem cabling
must support it. This does not enable software XON/XOFF processing.

### `COM_NO_FLOW`

Disable serial flow control. At high speeds, a receiver which cannot keep up
may lose bytes. Use this only when the surrounding serial configuration
requires it.

## Paging policy

[`od_control.od_okaytopage`](../control/runtime.md#od_okaytopage) determines
whether [`od_page()`](../api/od_page.md) may alert the local operator.

### `PAGE_DISABLE`

Paging is unavailable regardless of the configured start and end times. The
door can use this temporarily when the sysop must not be disturbed.

### `PAGE_ENABLE`

Paging is available regardless of configured hours. A caller can still cancel
the page by submitting an empty reason, and the page ends normally if the sysop
does not answer within [`od_page_len`](../control/customization.md#od_page_len) seconds.

### `PAGE_USE_HOURS`

OpenDoors compares the current local time with
[`od_pagestartmin`](../control/runtime.md#od_pagestartmin) and
[`od_pageendmin`](../control/runtime.md#od_pageendmin), expressed as minutes
after midnight. This is the normal tri-state “maybe” policy.

## Disabled automatic behavior

Combine these bits in
[`od_control.od_disable`](../control/customization.md#od_disable). A set bit
turns off one OpenDoors behavior. Preserve unrelated bits when changing the
mask:

```c
od_control.od_disable |= DIS_NAME_PROMPT;
```

### `DIS_INFOFILE`

Skip the ordinary drop-file search, including `BBSDEV_DRP` and `DOORDROP_INI`, and select
[`NO_DOOR_FILE`](#no_door_file) so there is no drop file to rewrite.
The configuration reader runs earlier and can still read a
[custom file](../../guides/door-information-formats.md). Omit those
settings as well to prevent all drop-file reads.

### `DIS_CARRIERDETECT`

Do not automatically terminate when the active transport reports loss of
carrier/connection. [`od_carrier()`](../api/od_carrier.md) can still report the
state, allowing the application to implement its own policy.

Use this carefully: continuing to write after a disconnected socket or modem
does not restore the caller.

### `DIS_TIMEOUT`

Disable automatic termination when the caller's available BBS/door time
expires. It does not disable finite timeouts explicitly passed to input
functions and does not disable inactivity handling. Initialization clears
this bit when `BBSDEV.DRP` supplies a finite deadline or `DOORDROP.INI` supplies `TIME_LEFT`.

### `DIS_LOCAL_OVERRIDE`

Prevent a zero BPS value read from door information from overriding an
explicitly configured locked speed and forcing local mode. This is intended for
setups where zero has a format-specific meaning and the application has a more
reliable connection setting.

### `DIS_BPS_SETTING`

Prevent OpenDoors from passing the selected BPS rate to the communications
implementation when it opens the connection. The BBS, driver, or existing
device configuration remains responsible for the rate. Historically this was
used to stop OpenDoors from changing a FOSSIL driver's locked rate; in the
current Win32 serial path it likewise leaves the DCB baud setting unchanged.
This bit does not select a different communication method.

### `DIS_LOCAL_INPUT`

Prevent ordinary local keyboard input from entering the door's common input
queue while leaving recognized local operator function keys available. Remote
input continues normally.

### `DIS_SYSOP_KEYS`

Disable local operator function keys as well as local door input. Use this when
the application or host owns the complete local keyboard. It is broader than
`DIS_LOCAL_INPUT`.

### `DIS_DTR_DISABLE`

On Win32, disable the shutdown procedure which sends
[`od_disable_dtr`](../control/customization.md#od_disable_dtr) to prevent a
modem from responding to a later DTR transition. That procedure is considered
only for a serial port OpenDoors opened itself while carrier remains present.
It is skipped for caller-supplied handles, Door32, sockets, and local sessions.

### `DIS_NAME_PROMPT`

Do not prompt for the caller's name when OpenDoors automatically enters local
mode without user information. The application must tolerate or supply the
remaining default name.

### `DIS_SIGHUP`

Set this bit before initialization on Unix when the application manages
`SIGHUP`. OpenDoors leaves the signal mask and pending hangups alone for the
entire session. Changing the bit later has no effect. Report a disconnect
with [`od_notify_hangup()`](../api/od_notify_hangup.md). Standard I/O still
detects end of stream independently. This bit has no effect on other platforms.

### `DIS_WILDCAT`

Ignore automatic Wildcat companions. Read and update the primary DOOR.SYS normally. This applies to both direct and saved startup.

### `DIS_WRITEBACK`

Leave primary and companion files untouched on exit, including disconnect and timeout. The exit snapshot still includes restored minutes. The application owns any BBS updates.

### `DIS_RIP_CLEAR`

Skip only the initial RIP screen clear. Detection, reported capabilities and subsequent output remain enabled.

### `OD_EOF_DISCONNECT`

Set this bit in [`od_control.od_disable`](../control/customization.md#od_disable) to request a disconnect even for a
local Unix stream. Clear the bit to restore normal carrier handling.

### `DIS_KEEP_ON_EOF`

Compatibility spelling of `OD_EOF_DISCONNECT`.

On Unix stdio, disconnect after EOF once the input queue and decoder are empty. This applies even in local mode or with carrier detection disabled. It leaves modem detection, session classification and descriptor ownership unchanged.

### `DIS_REMOTE_STDIO`

Treat an existing Unix stdio connection as local before registering the session. Keep its stream, numbered port, node and caller. By default EOF leaves the local session active. Inherited descriptors remain open and caller-owned. A DOOR32 type-1 endpoint may be a raw stream socket when the file supplies the connection. Forced ports, explicit socket overrides, Telnet and other platforms are incompatible.

## BBS event status

[`od_control.event_status`](../control/caller.md#event_status) uses these
values when the selected door-information format supplies a pending event.

### `ES_DELETED`

Value 0, the record-format status named “deleted.” The current library copies
this value from compatible `EXITINFO.BBS` records and writes it back. OpenDoors
does not otherwise distinguish it from any other status which is not
`ES_ENABLED`.

### `ES_ENABLED`

Value 1. This is the only status for which OpenDoors treats the accompanying
event information as valid. The RemoteAccess local personality displays the
next-event time and error level when this value is present.

### `ES_DISABLED`

Value 2, the record-format status named “disabled.” Like `ES_DELETED`, it is
copied through supported `EXITINFO.BBS` records. The current library does not
use it for scheduling and treats it only as a value other than `ES_ENABLED`.

## Inspected transports

[Original transport](../api/od_get_dropfile_transport.md) method codes follow.

### `OD_TRANSPORT_UNKNOWN`

No recognized transport token.

### `OD_TRANSPORT_LOCAL`

Local caller. Ignore placeholder endpoints.

### `OD_TRANSPORT_STDIO`

Standard input and output.

### `OD_TRANSPORT_SERIAL`

Serial port or inherited serial descriptor, including DOOR32 type 1.

### `OD_TRANSPORT_WINSERIAL`

Windows serial handle.

### `OD_TRANSPORT_SOCKET`

Raw stream socket.

### `OD_TRANSPORT_TELNET`

Socket requiring Telnet processing.

### `OD_TRANSPORT_HANDLE`

Inherited untyped handle.

### `OD_TRANSPORT_UART`

Hardware UART.

### `OD_TRANSPORT_FOSSIL`

FOSSIL driver.
