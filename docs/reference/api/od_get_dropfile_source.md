# `od_get_dropfile_source()`

Read the original fields from an inspected caller.

## Synopsis

```c
BOOL od_get_dropfile_source(const tODCaller *caller, tODDropSource *source);
```

## Description

Supply the original pointer returned by
[inspection](od_inspect_dropfile.md). The [fields](../types.md#toddropsource)
borrow storage from that record. Copy strings before calling
[od_free_dropfile](od_free_dropfile.md) if they need to outlive it.

## Return value

True on success. The function performs no file or session operations.

## Errors

A null pointer or unsupported record returns false and leaves the destination unchanged.

## Example

```c
tODDropSource source;
if(od_get_dropfile_source(caller, &source) && source.baud)
   puts(source.baud);
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller)
