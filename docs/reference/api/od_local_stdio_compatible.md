# `od_local_stdio_compatible()`

Check a proposed local stream launch before initializing OpenDoors.

## Synopsis

```c
BOOL od_local_stdio_compatible(const char *path, BOOL explicitPath);
```

## Description

Use this check on Unix when requesting local classification for an existing
stream. Supply the configured path or `NULL`. Pass [`TRUE`](../constants/general.md#true) for a path locked
in by an explicit drop-file override. With [`FALSE`](../constants/general.md#false), the check considers
`BBSDEV_DRP` first and the `DOORDROP_INI` handoff when applicable.

The check reads caller metadata without adopting an endpoint or consuming
the process's initialization opportunity. It concerns the declared transport.
A type-1 DOOR32 stream can be local even if the descriptor is a socket.
When overriding the connection, validate that endpoint separately.

## Return value

[`FALSE`](../constants/general.md#false) for a known socket or Telnet launch or an invalid environment handoff.
[`TRUE`](../constants/general.md#true) includes cases where ordinary discovery has yet to resolve the caller.

## Errors

This is a preflight check. A successful check cannot guarantee the file is
valid or unchanged at startup. Use a saved record for deterministic selection.

## Example

```c
if (od_local_stdio_compatible("door32.sys", FALSE))
    od_control.od_disable |= DIS_REMOTE_STDIO;
```

## See also

[Launch precedence](../../guides/launcher-options.md), [Saved startup](od_init_from.md)
