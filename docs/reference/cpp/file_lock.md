# `file_lock` (C++20)

Acquire a standalone file lock.

## Synopsis

```cpp
explicit file_lock(std::string_view path, lock_mode mode = lock_mode::exclusive,
                   std::optional<duration> timeout = {});
file_lock(const std::filesystem::path& path, lock_mode mode,
          std::optional<duration> timeout, lock_strategy strategy);
```

## Description

Move assignment releases the previous ticket and transfers ownership.
For example, an existing optional guard can receive the result of
`file_lock::try_lock(path)`. Assigning an empty optional releases its lock.
Self-move assignment leaves a guard intact.

Choose a dedicated file for each resource. Multiple readers may share it.
A writer needs exclusive access. Each acquisition survives disconnect and
shutdown. The wait never starts or services a door session.

Use lock_mode::shared for readers. Omit the timeout for an unbounded wait
or supply a zero duration to poll once. Destruction releases the lock.
For an empty result on contention use [try_lock](file_lock-try_lock.md).

For native paths pass an explicit `lock_strategy::portable` or
`lock_strategy::native`. Use one convention for all participants.

## Return value

Construction creates a move-only guard.

## Errors

Contention at expiry gives errc::timeout. Invalid arguments and filesystem failures throw error.
The path overload reports OS failures with `std::filesystem::filesystem_error`,
including the operation, path and system error code.

## Example

```cpp
opendoors::file_lock ticket("scores.lck", opendoors::lock_mode::shared);
```

## See also

[File lock rules](../../guides/multinode.md#independent-file-locks), [file_lock::release](file_lock-release.md)
