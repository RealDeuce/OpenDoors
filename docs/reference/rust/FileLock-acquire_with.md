# `FileLock::acquire_with` (Rust)

Choose the lock convention for a native path.

## Synopsis

```rust
pub fn acquire_with(path: impl AsRef<Path>, mode: LockMode,
    timeout: Option<Duration>, strategy: LockStrategy) -> Result<Self>
```

Related types · [`FileLock`](types.md#filelock) · [`LockMode`](types.md#lockmode) · [`LockStrategy`](types.md#lockstrategy)

## Description

Use one convention for every participant. Portable locks retain OpenDoors
byte ranges. Native locks use `flock` and reject a final symlink on Unix.
On Windows they lock the first byte in shared or exclusive mode.
Use a dedicated persistent file per resource. A poll waits zero milliseconds.
No session starts or receives service while waiting.

Use `LockStrategy::Portable` or `LockStrategy::Native`. Supply `None` to wait
indefinitely.

## Return value

An owned ticket. Drop it or call `release`.

## Errors

Contention returns `Error::Timeout`. An OS failure returns `Error::FileLock` with the operation, path and source. Invalid arguments return a validation error.

## Example

```rust
use opendoors::{FileLock, LockMode, LockStrategy};
let ticket = FileLock::acquire_with("Ω.lock", LockMode::Shared,
    Some(std::time::Duration::ZERO), LockStrategy::Native)?;
ticket.release()?;
```

## See also

[File lock rules](../../guides/multinode.md#independent-file-locks)
