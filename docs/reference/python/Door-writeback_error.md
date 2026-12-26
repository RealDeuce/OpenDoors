# `Door.writeback_error` (Python)

Check the drop-file result after explicit or automatic shutdown.

## Synopsis

```python
door.writeback_error: int | None
opendoors.writeback_error() -> int | None
```

## Description

Read this separately from the [shutdown reason](Door-exit_info.md). A caller can
disconnect and a host update can fail during the same shutdown.
The property on `Door` and `AsyncDoor` is synchronous. It stays `None` on an unopened instance. The module function reads the process-wide result.

## Return value

Returns `None` until the return phase completes, including inside the exit
hook. Once ready, zero means no writeback failure was reported. This
includes read-only formats and disabled writeback. A positive value is
a [native error number](../constants/errors.md).

## Errors

The query itself cannot fail. Continue to check normal shutdown errors.

## Example

```python
from opendoors import writeback_error

code = writeback_error()
if code:
    print("Drop-file error", code)
```

## See also

[Native writeback result](../api/od_get_writeback_error.md)
