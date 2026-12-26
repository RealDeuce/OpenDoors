# `FileLock::release` (Rust)

Release one acquisition and check the result.

## Synopsis

```rust
pub fn release(self) -> Result<()>
```

Related type · [`FileLock`](types.md#filelock)

## Description

Flush and close the protected data first. Release once for each successful
acquisition. A cleanup failure still consumes the ticket.

## Return value

Success consumes the guard.

## Errors

Cleanup failure returns a native error.

## Example

```rust
lock.release()?;
```

## See also

[File lock rules](../../guides/multinode.md#independent-file-locks), [FileLock::acquire](FileLock-acquire.md)
