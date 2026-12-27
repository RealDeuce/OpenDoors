# `od_lock_file()`

Acquire an independent file lock with a filesystem path and error details.

## Synopsis

```c
tODReserveResult od_lock_file(const tODPathChar *path, BOOL shared,
    tODMilliSec timeout, INT strategy, tODFileLock **result, tODLockError *error);
```

## Description

Use a wide path on Windows and a byte string on Unix and DOS.
Use one convention for every participant. Portable locks retain OpenDoors
byte ranges. Native locks use `flock` and reject a final symlink on Unix.
On Windows they lock the first byte in shared or exclusive mode.
Use a dedicated persistent file per resource. A poll waits zero milliseconds.
No session starts or receives service while waiting.

Supply [`OD_LOCK_PORTABLE`](../constants/session.md#od_lock_portable) or [`OD_LOCK_NATIVE`](../constants/session.md#od_lock_native). On DOS only the portable
strategy is available. Use OD_NO_TIMEOUT to retry indefinitely.
Pass a writable `result` and optionally an `error` slot. Release a successful
ticket with [od_unlock_file](od_unlock_file.md).

## Return value

`OD_RESERVE_ACQUIRED` supplies a ticket. `OD_RESERVE_PENDING` means contention at timeout. Failure clears the ticket.

## Errors

`OD_RESERVE_ERROR` reports invalid parameters, unavailable strategies or OS failures. The optional diagnostic gives a static operation string and OS code where available. Null and zero mean no diagnostic.

## Example

```c
tODFileLock *lock;
tODLockError problem;
if (od_lock_file(path, FALSE, 0, OD_LOCK_NATIVE, &lock, &problem)
    == OD_RESERVE_ACQUIRED) {
    update();
    od_unlock_file(lock);
}
```

## See also

[File lock rules](../../guides/multinode.md#independent-file-locks)
