# `LockFileWith` (Go)

Choose the lock convention for a native path.

## Synopsis

```go
func LockFileWith(path string, mode LockMode, timeout time.Duration, strategy LockStrategy) (*FileLock, error)
```

## Description

Use one convention for every participant. Portable locks retain OpenDoors
byte ranges. Native locks use `flock` and reject a final symlink on Unix.
On Windows they lock the first byte in shared or exclusive mode.
Use a dedicated persistent file per resource. A poll waits zero milliseconds.
No session starts or receives service while waiting.

Choose `PortableLock` or `NativeLock`. Use `WaitForever` for unlimited retries.
Windows takes UTF-8 paths. Unix accepts raw path bytes.

## Return value

One ticket on success. Call `Close` once done.

## Errors

Contention returns `ErrTimeout`. OS failures return an `*os.PathError` matching both `ErrNative` and the underlying system error. Invalid arguments return a validation error.

## Example

```go
lock, err := od.LockFileWith("Ω.lock", od.SharedLock, 0, od.NativeLock)
if err != nil { return err }
defer lock.Close()
```

## See also

[File lock rules](../../guides/multinode.md#independent-file-locks)
