# `Door.writeback_info` (Python)

Identify a failed BBS update after explicit shutdown or carrier loss.

## Synopsis

```python
door.writeback_info: WritebackInfo | None
opendoors.writeback_info() -> WritebackInfo | None
```

## Description

[WritebackInfo](types.md#writebackinfo) is frozen. The synchronous property
on `Door` and `AsyncDoor` stays `None` for unopened instances. The module
function reads the process-wide result.

## Return value

The query gives `None` until accounting finishes, including in
the exit hook. A completed result contains the same code as
[writeback_error](Door-writeback_error.md). Zero includes skipped updates.
The category distinguishes a missing or changed host record from other
I/O errors. The path identifies the affected file, which can be the primary
even when writing a companion. The system error is the C runtime errno
when available.

## Errors

Keep the shutdown reason and the writeback diagnostic separately.
A disconnect can coincide with a failed return.

## Example

After leaving the context and handling any `SessionEnded` exception,
check both outcomes independently.

```python
import sys
import opendoors

session = opendoors.exit_info()
if session is not None and session.reason is opendoors.ExitReason.CARRIER_LOST:
    print("Caller disconnected", file=sys.stderr)

info = opendoors.writeback_info()
if info is not None and info.code:
    print(info.path, info.issue.name, info.code, info.system_error, file=sys.stderr)
```

## See also

[Native accounting result](../api/od_get_writeback_info.md)
