# `file_lock::try_lock` (C++20)

Poll for a shared or exclusive file lock.

## Synopsis

```cpp
static std::optional<file_lock> try_lock(const std::filesystem::path& path,
    lock_mode mode = lock_mode::exclusive,
    lock_strategy strategy = lock_strategy::portable);
```

## Description

Make a single acquisition attempt. Choose a dedicated persistent
lock file and use the same convention in every process. The portable
strategy is the default. Native locking uses Unix flock or a Windows
byte-zero lock. A poll never retries contention. A filesystem operation
itself may block. No caller session is required or serviced.

## Return value

A move-only guard on success. Only contention returns `std::nullopt`. Release explicitly or let the guard leave scope.

## Errors

Invalid arguments throw `error`. OS diagnostics propagate as `std::filesystem::filesystem_error`.

## Example

```cpp
auto lock = od::file_lock::try_lock("game.lck", od::lock_mode::shared,
                                    od::lock_strategy::native);
if (!lock) return;
```

## See also

[Independent file locks](../../guides/multinode.md#independent-file-locks)
