# `od_get_dropfile_path()`

Copy the configured drop-file path to caller-owned storage.

## Synopsis

```c
size_t od_get_dropfile_path(char *buffer, size_t size);
```

## Description

Pass `NULL` and zero to query the required buffer size in bytes, including
the terminating null byte. Otherwise supply a writable buffer of at least
that size. The caller owns the buffer and can retain the copy after shutdown.

Before [`od_init()`](od_init.md) this reads the current default, including
direct assignments to [`od_control.info_path`](../control/connection.md#info_path).
Initialization restores any explicit path override. A directory stays a
directory, and discovery through the environment alone leaves the setting
empty. The filename selected for writeback is stored separately.

## Return value

Returns the required size on success, including one byte for an empty path.
Returns zero on failure and leaves the buffer untouched.

## Errors

[`ERR_PARAMETER`](../constants/errors.md#err_parameter) indicates an
undersized buffer or a null buffer with nonzero size.

## Example

```c
size_t size = od_get_dropfile_path(NULL, 0);
char *path = size ? malloc(size) : NULL;
if(path && od_get_dropfile_path(path, size))
   printf("%s\n", path);
free(path);
```

## See also

[`od_set_dropfile_path()`](od_set_dropfile_path.md),
[`od_set_overrides()`](od_set_overrides.md)
