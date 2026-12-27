# `od_get_writeback_error()`

Read the final drop-file accounting result after explicit or automatic shutdown.

## Synopsis

```c
INT od_get_writeback_error(void);
```

## Description

The [exit snapshot](od_get_exit_info.md) records why the door ended.
OpenDoors publishes the writeback result separately, after processing the
primary and any companion. For example, a caller can disconnect and the BBS
can replace the primary before OpenDoors returns an edited balance. The
snapshot still reports carrier loss and this query reports the return error.

The result lasts for the process session. Reading it neither starts a
session nor clears the current diagnostic. A returning C host can check it
after [od_exit](od_exit.md) or after a call that ended the session.

## Return value

* `-1` while pending, including inside the before-exit hook.
* [`ERR_NONE`](../constants/errors.md#err_none) after the return phase if no
  writeback failure was reported. This includes read-only formats, unchanged
  files and sessions with writeback disabled.
* A positive [native error code](../constants/errors.md) if a return failed.
  This includes refusal to overwrite a changed file.

## Errors

The query itself cannot fail. A zero result does not establish that any
bytes changed. Keep normal operation and shutdown error checks as well.

## Example

```c
INT code = od_get_writeback_error();
if(code > 0)
   fprintf(stderr, "Drop-file update failed (%d)\n", code);
```

Use [od_get_writeback_info](od_get_writeback_info.md) to distinguish a
stale file from an I/O failure and identify the affected path.

## See also

[Host updates](od_exit.md), [Shutdown reasons](od_get_exit_info.md)
