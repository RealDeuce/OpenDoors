# `LockFile` (Go)

Reserve a resource independently of a door.

## Synopsis

```go
func LockFile(path string, mode LockMode, timeout time.Duration) (*FileLock, error)
```

## Description

Choose a dedicated file for each resource. Multiple readers may share it.
A writer needs exclusive access. Each acquisition survives disconnect and
shutdown. The wait never starts or services a door session.

Use SharedLock for a reader or ExclusiveLock for a writer. Zero polls once
and WaitForever retries indefinitely. Always close a successful acquisition.

## Return value

One owned ticket on success.

## Errors

Contention returns ErrTimeout. System errors return an `*os.PathError` matching `ErrNative`. See [LockFileWith](LockFileWith.md) to change strategy.

## Example

```go
lock, err := od.LockFile("scores.lck", od.ExclusiveLock, time.Second)
if err != nil { return err }
defer lock.Close()
```

## See also

[File lock rules](../../guides/multinode.md#independent-file-locks), [FileLock.Close](FileLock-Close.md)
