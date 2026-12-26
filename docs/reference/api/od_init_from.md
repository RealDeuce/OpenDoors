# `od_init_from()`

Start a session from a saved caller.

## Synopsis

```c
void od_init_from(const tODCaller *caller);
```

## Description

Use the inspected caller instead of searching for a drop file. All other
session overrides still apply. The source file need no longer exist for
the read-only formats. The usual one-initialization rule applies.

Borrow the original record from [od_inspect_dropfile](od_inspect_dropfile.md)
for the duration of this call. Keep the launcher's connection open until
startup. Normal transport ownership begins at initialization.

For Wildcat, [check companions](od_check_wildcat.md) before committing to
startup. Inspection alone validates only the primary. Companion errors at
native initialization can terminate the process.

## Return value

No return value.

## Errors

A null record or a saved socket or Telnet transport combined with
[local stdio](../constants/session.md#dis_remote_stdio) gives
[`ERR_PARAMETER`](../constants/errors.md#err_parameter) before initialization.
An explicit connection override replaces the saved transport for this check.
Startup follows [od_init](od_init.md) error handling.

## Example

```c
od_init_from(caller);
od_free_dropfile(caller);
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller)
