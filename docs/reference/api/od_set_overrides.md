# `od_set_overrides()`

Make selected startup settings take precedence over the launcher record.

## Synopsis

```c
BOOL od_set_overrides(WORD fields);
```

## Description

Set the desired values in [`od_control`](../control/index.md) and pass a
bitwise OR of [startup override flags](../constants/session.md#startup-overrides)
before [`od_init()`](od_init.md) or any implicit initialization. Each call
copies the selected fields. Later calls replace the selected values and
retain unrelated selections. Selecting local mode clears any earlier path
and endpoint selections. An explicit endpoint supersedes a previous
local selection. Combine [`OD_OVERRIDE_NODE`](../constants/session.md#od_override_node) and
[`OD_OVERRIDE_DROP`](../constants/session.md#od_override_drop) to use
node zero with a caller file. If a socket or device handle is selected,
[`od_init()`](od_init.md) keeps that connection and uses node 1 in place of zero.
Local stdio can use node zero.

For [`OD_OVERRIDE_DROP`](../constants/session.md#od_override_drop), set the
file or directory with [`od_set_dropfile_path()`](od_set_dropfile_path.md)
or assign a short path directly to [`info_path`](../control/connection.md#info_path).

[`OD_OVERRIDE_COLUMNS`](../constants/session.md#od_override_columns) and
[`OD_OVERRIDE_ROWS`](../constants/session.md#od_override_rows) capture
the [terminal dimensions](../../guides/launcher-options.md#terminal-dimensions)
independently. Each selected dimension must be at least 1.

[`OD_OVERRIDE_GRAPHICS`](../constants/session.md#od_override_graphics)
captures the ANSI, AVATAR and RIP flags together. See
[graphics modes](../../guides/launcher-options.md#graphics-modes) for the
flag combinations and writeback rules.

Caller strings use CP437. OpenDoors converts them for UTF-8 caller records.
An explicit raw socket bypasses Telnet processing even for type-2 DOOR32.SYS.
An explicit socket conflicts with [local stdio](../constants/session.md#dis_remote_stdio)
and fails validation.
The [native parser](od_parse_cmd_line.md) retains its existing precedence.
Call this function after parsing if the application needs stronger precedence.

The overrides apply once. A time limit can shorten the available session.
The BBS retains the unused portion. Other unchanged overrides are excluded
from normal drop-file updates. See [launcher options](../../guides/launcher-options.md).

## Return value

Returns [`TRUE`](../constants/general.md#true) on success and
[`FALSE`](../constants/general.md#false) on failure.

## Errors

[`ERR_MEMORY`](../constants/errors.md#err_memory) indicates that copying the
path failed. The previous selection remains in effect.

[`ERR_PARAMETER`](../constants/errors.md#err_parameter) indicates initialization
has begun, an unknown flag, a zero dimension, a negative balance, a cap above
1440 minutes, an empty path, an invalid or unsupported endpoint, or
[`OD_OVERRIDE_LOCAL`](../constants/session.md#od_override_local) combined with
[`OD_OVERRIDE_CONNECTION`](../constants/session.md#od_override_connection) in the same
call. The previous override selection is preserved. Values the application
already wrote to [`od_control`](../control/index.md) remain there and may
affect a later [`od_init()`](od_init.md).

## Example

```c
od_control.od_node = 3;
od_control.user_timelimit = 20;
if(!od_set_overrides(OD_OVERRIDE_NODE | OD_OVERRIDE_TIMELEFT))
   return 1;
od_init();
```

## See also

[`od_set_port()`](od_set_port.md), [`od_exit()`](od_exit.md)
