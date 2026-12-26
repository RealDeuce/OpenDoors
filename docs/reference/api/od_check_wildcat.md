# `od_check_wildcat()`

Check companions for a known Wildcat-style primary before session startup.

## Synopsis

```c
INT od_check_wildcat(const tODCaller *caller, const char *path,
    BOOL explicitPath, char *failed, size_t capacity, INT *reason);
```

## Description

Supply a live inspected record, or pass NULL for the record and supply
the path of a DOOR.SYS file. A record takes precedence. For a path, set
`explicitPath` when an explicit drop-file override wins over the environment.
A default path yields to BBSDEV_DRP. Skip the check when
[companion discovery](../../guides/launcher-options.md#wildcat-companion-files)
is disabled.

This checks companions only. A missing or invalid primary, an unresolved
directory search or another format can leave nothing to check. Use
[inspection](od_inspect_dropfile_detailed.md) to validate the primary.
No connection is adopted, files remain untouched and the initialization
attempt stays available. Startup reads the companions again. Changes between
the check and startup can still cause a fatal native initialization error.

## Return value

Returns [`OD_DROP_OK`](../constants/session.md#od_drop_ok) for a successful
check or no applicable companion. Other results identify an ambiguous
filename, invalid record or I/O failure.

## Errors

An optional separate output buffer receives the offending companion path.
Allow the primary path length plus 16 bytes. The result is empty if the path
is unavailable or too long. An optional reason receives the runtime error
number when available and zero otherwise.

## Example

```c
char failed[512];
INT reason;
INT issue = od_check_wildcat(caller, NULL, TRUE, failed, sizeof failed, &reason);
if(issue != OD_DROP_OK)
   fprintf(stderr, "%s (companion error %d, system error %d)\n", failed, issue, reason);
```

## See also

[Saved startup](od_init_from.md), [Inspect a primary](od_inspect_dropfile.md)
