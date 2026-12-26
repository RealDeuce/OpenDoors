# `od_inspect_dropfile_detailed()`

Inspect a launch record with file-system diagnostics.

## Synopsis

```c
const char *od_inspect_dropfile_detailed(const char *path, INT mode,
    const INT *formats, WORD count, const tODCaller **result, INT *category,
    char *failed, size_t capacity, INT *reason);
```

## Description

Uses the selection and ownership rules of
[`od_inspect_dropfile_ex()`](od_inspect_dropfile_ex.md).
On failure, an optional writable buffer receives the selected path, or
the directory if selection failed. Allow the input path length plus 16
bytes for a directory search. A nonempty buffer receives an empty string
when the path is unavailable or will not fit. The buffer must be separate
from the input. The optional reason receives the C runtime error number for
a missing or inaccessible file when available, otherwise zero.

## Return value

A static diagnostic on failure or NULL on success. Release a successful
record with [`od_free_dropfile()`](od_free_dropfile.md).
