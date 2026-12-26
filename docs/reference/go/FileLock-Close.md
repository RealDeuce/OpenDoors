# `FileLock.Close` (Go)

Release one acquisition.

## Synopsis

```go
func (l *FileLock) Close() error
```

## Description

Flush and close the protected data first. Release once for each successful
acquisition. A cleanup failure still consumes the ticket. Copies share the same release state.

## Return value

Nil on success or repeated close.

## Errors

ErrNative reports a cleanup failure.

## Example

```go
return lock.Close()
```

## See also

[File lock rules](../../guides/multinode.md#independent-file-locks), [LockFile](LockFile.md)
