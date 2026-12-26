# `od_unlock_file()`

Release one file ticket.

## Synopsis

```c
BOOL od_unlock_file(tODFileLock *ticket);
```

## Description

Flush and close the protected data first. Release once for each successful
acquisition. A cleanup failure still consumes the ticket.

## Return value

TRUE on success.

## Errors

NULL and release errors return FALSE. Never reuse a consumed ticket.

## Example

```c
if(!od_unlock_file(ticket)) return 1;
```

## See also

[File lock rules](../../guides/multinode.md#independent-file-locks), [od_lock_file](od_lock_file.md)
