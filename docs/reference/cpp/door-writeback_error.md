# `door::writeback_error` (C++20)

Check the drop-file result after explicit or automatic shutdown.

## Synopsis

```cpp
static std::optional<int> writeback_error() noexcept;
```

## Description

Read this separately from the [shutdown reason](door-exit_info.md). A caller can
disconnect and a host update can fail during the same shutdown.
The static query remains available after destruction of the door object.

## Return value

Returns `std::nullopt` until the return phase completes, including inside the exit
hook. Once ready, zero means no writeback failure was reported. This
includes read-only formats and disabled writeback. A positive value is
a [native error number](../constants/errors.md).

## Errors

The query itself cannot fail. Continue to check normal shutdown errors.

## Example

```cpp
if (auto code = opendoors::door::writeback_error(); code && *code)
    std::cerr << "Drop-file error " << *code << '\n';
```

## See also

[Native writeback result](../api/od_get_writeback_error.md)
