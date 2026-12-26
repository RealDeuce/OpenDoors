# `od_get_exit_info()`

Read the final session values during or after shutdown.

## Synopsis

```c
const tODExitInfo *od_get_exit_info(void);
```

## Description

OpenDoors saves the [snapshot](../types.md#todexitinfo) once, after restoring
withheld minutes and before invoking
[`od_control.od_before_exit`](../control/customization.md#od_before_exit).
This accessor is safe inside that hook. It does not initialize OpenDoors or
enter the kernel. Use the same serialization as other C calls.

The snapshot preserves the session graphics flags before any callback edits
or drop-file restoration. Its [reason](../constants/session.md#shutdown-reasons)
is independent of the requested errorlevel. Later cleanup errors do not change it.

When shutdown returns to the application, check [od_get_writeback_error](od_get_writeback_error.md)
for a separate drop-file error, including after carrier loss.

## Return value

Returns `NULL` until the snapshot is ready. The library owns the read-only
result. It remains valid after [`od_exit()`](od_exit.md) returns, until the
library is unloaded or the process ends.

## Errors

This accessor leaves the current diagnostic unchanged.

## Example

```c
const tODExitInfo *info = od_get_exit_info();
if(info && info->reason == OD_EXIT_CARRIER_LOST)
   fprintf(stderr, "Caller disconnected with %d minutes left.\n",
      (int)info->minutes_remaining);
```

## See also

[`od_exit()`](od_exit.md), [`od_kernel()`](od_kernel.md)
