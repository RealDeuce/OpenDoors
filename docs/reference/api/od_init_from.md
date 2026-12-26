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

## Return value

No return value.

## Errors

NULL gives ERR_PARAMETER. Startup follows [od_init](od_init.md) error handling.

## Example

```c
od_init_from(caller);
od_free_dropfile(caller);
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller)
