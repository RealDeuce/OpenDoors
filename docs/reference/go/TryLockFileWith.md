# `TryLockFileWith` (Go)

Poll once for a file lock.

## Synopsis

```go
func TryLockFileWith(path string, mode LockMode, strategy LockStrategy) (*FileLock, bool, error)
```

## Description

Make a single acquisition attempt. Choose a dedicated persistent
lock file and use the same convention in every process. The portable
strategy is the default. Native locking uses Unix flock or a Windows
byte-zero lock. A poll never retries contention. A filesystem operation
itself may block. No caller session is required or serviced.

## Return value

A lock and true on success. Call Close after use. Only contention returns `nil, false, nil`.

## Errors

Check the error before the boolean. OS failures retain an `*os.PathError`.

## Example

```go
lock, ok, err := od.TryLockFileWith("game.lck", od.SharedLock, od.NativeLock)
if err != nil { return err }
if !ok { return nil }
defer lock.Close()
```

## See also

[Independent file locks](../../guides/multinode.md#independent-file-locks)
