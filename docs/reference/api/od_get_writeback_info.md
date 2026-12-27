# `od_get_writeback_info()`

Read the completed drop-file update independently of the shutdown reason.

## Synopsis

```c
INT od_get_writeback_info(const char **path, INT *issue, INT *reason);
```

## Description

All outputs are optional. Read the result after a call that returned from
explicit or automatic shutdown. The before-exit hook runs too early.
Once published, the result remains available for the process session.

* `path` receives the affected host filename or NULL. It can be relative.
  OpenDoors owns the string. Do not modify or free it.
* `issue` receives [OD_WRITEBACK_OK](../constants/session.md#od_writeback_ok),
  [OD_WRITEBACK_STALE](../constants/session.md#od_writeback_stale) or
  [OD_WRITEBACK_IO](../constants/session.md#od_writeback_io).
* `reason` receives the C runtime error number when available, otherwise zero.
  A content mismatch can have no runtime error.

A replaced primary can prevent a companion update. In that case check the
primary path in the result before investigating the companion. Never retry
by blindly writing the caller's data over the replacement.

## Return value

Same as [od_get_writeback_error](od_get_writeback_error.md). The call
returns -1 while pending and leaves outputs untouched. Zero includes skipped
updates. A positive native error code indicates failure. Use the category
to distinguish failures that share the same code.

## Errors

The query itself cannot fail. Read [od_get_exit_info](od_get_exit_info.md)
separately to see why the session ended.

## Example

```c
const char *path;
INT issue, reason;
INT code = od_get_writeback_info(&path, &issue, &reason);
if(code > 0)
   fprintf(stderr, "%s failed (issue %d, native %d, errno %d)\n",
           path ? path : "Host update", issue, code, reason);
```

## See also

[Host updates](od_exit.md), [Shutdown reasons](od_get_exit_info.md)
