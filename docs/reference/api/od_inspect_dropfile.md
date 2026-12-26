# `od_inspect_dropfile()`

Validate a caller file without starting a session or adopting a handle.

## Synopsis

```c
const char *od_inspect_dropfile(const char *path, INT format,
    const tODCaller **result);
```

## Description

Inspection preserves the original spelling, encoded bytes and account
identifier before clipping or case changes. The connection and endpoint
describe the source file before session overrides. See [Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller).

Pass a complete filename or a directory and NO_DOOR_FILE for automatic recognition,
or specify a required format. Directories require one unambiguous match. The caller owns the result and its strings.
Pass the original pointer to [od_init_from](od_init_from.md) and then
[od_free_dropfile](od_free_dropfile.md).

## Return value

NULL on success, with a read-only [tODCaller](../types.md#todcaller) in `*result`.

## Errors

A static diagnostic string on failure. A supplied output slot is cleared.

## Example

```c
const tODCaller *caller;
const char *error = od_inspect_dropfile("DOOR32.SYS", DOOR32SYS, &caller);
if(error) return 1;
od_init_from(caller);
od_free_dropfile(caller);
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller)
