# `od_lock_file()`

Acquire a session-independent file reservation.

## Synopsis

```c
tODReserveResult od_lock_file(const char *path, BOOL shared,
    tODMilliSec timeout, tODFileLock **result);
```

## Description

Choose a dedicated file for each resource. Multiple readers may share it.
A writer needs exclusive access. Each acquisition survives disconnect and
shutdown. The wait never starts or services a door session.

Pass TRUE for a reader or FALSE for a writer. A zero timeout polls once,
a finite timeout limits retries in milliseconds and OD_NO_TIMEOUT waits
indefinitely. A pending result leaves no queued request.

## Return value

`OD_RESERVE_ACQUIRED` stores an owned ticket in `*result`.
`OD_RESERVE_PENDING` indicates contention. The output is NULL on failure or timeout.

## Errors

`OD_RESERVE_ERROR` reports invalid arguments or failure to open or lock the file.

## Example

```c
tODFileLock *ticket;
if(od_lock_file("SCORES.LCK", FALSE, 500, &ticket) == OD_RESERVE_ACQUIRED)
{
    /* Update and close SCORES.DAT here. */
    if(!od_unlock_file(ticket)) return 1;
}
```

## See also

[File lock rules](../../guides/multinode.md#independent-file-locks), [od_unlock_file](od_unlock_file.md)
