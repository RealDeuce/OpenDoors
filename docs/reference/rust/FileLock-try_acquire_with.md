# `FileLock::try_acquire_with` (Rust)

Try to acquire a file lock without retries.

## Synopsis

```rust
pub fn try_acquire_with(path: impl AsRef<Path>, mode: LockMode, strategy: LockStrategy) -> Result<Option<Self>>
```

Related types · [`FileLock`](types.md#filelock) · [`LockMode`](types.md#lockmode) · [`LockStrategy`](types.md#lockstrategy)

## Description

Make a single acquisition attempt. Choose a dedicated persistent
lock file and use the same convention in every process. The portable
strategy is the default. Native locking uses Unix flock or a Windows
byte-zero lock. A poll never retries contention. A filesystem operation
itself may block. No caller session is required or serviced.

## Return value

`Ok(Some(guard))` on success and `Ok(None)` only for contention. Drop releases the guard.

## Errors

Invalid arguments and filesystem failures return an error. OS diagnostics retain the operation, path and cause.

## Example

```rust
if let Some(lock) = FileLock::try_acquire_with("game.lck", LockMode::Shared, LockStrategy::Native)? {
    lock.release()?;
}
```

## See also

[Independent file locks](../../guides/multinode.md#independent-file-locks)
