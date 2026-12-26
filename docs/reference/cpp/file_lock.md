# `file_lock` (C++20)

Acquire a standalone file lock.

## Synopsis

```cpp
explicit file_lock(std::string_view path, lock_mode mode = lock_mode::exclusive,
                   std::optional<duration> timeout = {});
```

## Description

Choose a dedicated file for each resource. Multiple readers may share it.
A writer needs exclusive access. Each acquisition survives disconnect and
shutdown. The wait never starts or services a door session.

Use lock_mode::shared for readers. Omit the timeout for an unbounded wait
or supply a zero duration to poll once. Destruction releases the lock.

## Return value

Construction creates a move-only guard.

## Errors

Contention at expiry gives errc::timeout. Invalid arguments and filesystem failures throw error.

## Example

```cpp
opendoors::file_lock ticket("scores.lck", opendoors::lock_mode::shared);
```

## See also

[File lock rules](../../guides/multinode.md#independent-file-locks), [file_lock::release](file_lock-release.md)
