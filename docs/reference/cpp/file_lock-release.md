# `file_lock::release` (C++20)

Release a guard early.

## Synopsis

```cpp
void release();
```

## Description

Flush and close the protected data first. Release once for each successful
acquisition. A cleanup failure still consumes the ticket. Calling again has no effect.

## Return value

No return value.

## Errors

Cleanup errors throw error with errc::native.

## Example

```cpp
ticket.release();
```

## See also

[File lock rules](../../guides/multinode.md#independent-file-locks), [file_lock](file_lock.md)
