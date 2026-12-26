# `FileLock::acquire` (Rust)

Acquire a standalone file lock.

## Synopsis

```rust
pub fn acquire(path: impl AsRef<Path>, mode: LockMode, timeout: Option<Duration>) -> Result<Self>
```

Related types · [`FileLock`](types.md#filelock) · [`LockMode`](types.md#lockmode)

## Description

Choose a dedicated file for each resource. Multiple readers may share it.
A writer needs exclusive access. Each acquisition survives disconnect and
shutdown. The wait never starts or services a door session.

Choose LockMode::Shared or LockMode::Exclusive. None waits indefinitely
and Some(Duration::ZERO) polls once. Drop attempts release.

## Return value

An owned FileLock.

## Errors

Contention at expiry gives Error::Timeout. Invalid paths or filesystem failures return an error.

## Example

```rust
let lock = FileLock::acquire("scores.lck", LockMode::Exclusive, Some(Duration::ZERO))?;
lock.release()?;
```

## See also

[File lock rules](../../guides/multinode.md#independent-file-locks), [FileLock::release](FileLock-release.md)
