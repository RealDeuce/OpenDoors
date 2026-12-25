# `od_set_dropfile_path()`

Set the default drop-file name or search directory before initialization.

## Synopsis

```c
BOOL od_set_dropfile_path(const char *path);
```

## Description

OpenDoors copies the null-terminated path. The caller may reuse or release
the input immediately. Pass `NULL` or an empty string to clear the default.
A failed allocation preserves the previous value. OpenDoors releases its
own storage on replacement or shutdown.

For paths up to 59 bytes, the copy lives in
[`od_control.info_path`](../control/connection.md#info_path). Longer paths
leave that array empty. A later nonempty assignment to the array supplies
a new default. OpenDoors consults the default during discovery, after
configuration processing. Native `-D` and `BBSDir` also set this default.

To require a particular file or directory, follow this call with
[`od_set_overrides()`](od_set_overrides.md) and
[`OD_OVERRIDE_DROP`](../constants/session.md#od_override_drop). This copies
the current path immediately. Later changes to the default leave that
selection intact. See [caller file selection](../../guides/launcher-options.md#selecting-a-caller-file)
for environment precedence and filename rules.

## Return value

Returns [`TRUE`](../constants/general.md#true) on success or
[`FALSE`](../constants/general.md#false) on failure.

## Errors

[`ERR_PARAMETER`](../constants/errors.md#err_parameter) means initialization
has begun. [`ERR_MEMORY`](../constants/errors.md#err_memory) means OpenDoors
could not allocate the copy.

## Example

```c
if(!od_set_dropfile_path(argv[1]) || !od_set_overrides(OD_OVERRIDE_DROP))
   return 1;
od_init();
```

## See also

[`od_get_dropfile_path()`](od_get_dropfile_path.md),
[`od_parse_cmd_line()`](od_parse_cmd_line.md), [`od_init()`](od_init.md)
