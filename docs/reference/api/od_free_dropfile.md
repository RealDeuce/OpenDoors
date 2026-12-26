# `od_free_dropfile()`

Release an inspected caller.

## Synopsis

```c
void od_free_dropfile(const tODCaller *caller);
```

## Description

Pass the original pointer returned by [od_inspect_dropfile](od_inspect_dropfile.md) once. All borrowed strings expire. The session retains its own copies.

## Return value

No return value.

## Errors

NULL has no effect.

## Example

```c
od_free_dropfile(caller);
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller)
