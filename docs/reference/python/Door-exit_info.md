# `Door.exit_info` (Python)

Read the saved shutdown snapshot.

## Synopsis

```python
door.exit_info: ExitInfo | None
opendoors.exit_info() -> ExitInfo | None
```

## Description

Read the [`ExitInfo`](types.md#exitinfo) property on `Door` or `AsyncDoor`,
including after leaving its context. An unopened Door or AsyncDoor returns `None`.
Use the module-level `exit_info()` for the process-wide snapshot. The module function is safe inside
`before_exit`. Neither form enters the session or waits for the worker.

The [snapshot](../types.md#todexitinfo) records the cause separately from
the requested errorlevel. It captures remaining minutes after restoring
withheld time and the session graphics flags before exit hooks or drop-file
restoration. The hangup flag records a disconnect request. Carrier loss alone
does not set it.

## Return value

Returns `None` until shutdown starts. The snapshot remains available after cleanup.

## Errors

Reading the saved value cannot fail and does not reenter the session.

## Example

```python
from opendoors import ExitReason, exit_info

info = exit_info()
if info is not None and info.reason is ExitReason.CARRIER_LOST:
    print(info.minutes_remaining)
```

## See also

[Writeback result](Door-writeback_error.md)

[`Door.poll`](Door-poll.md), [`od_get_exit_info()`](../api/od_get_exit_info.md)
