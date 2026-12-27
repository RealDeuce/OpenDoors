# `door::writeback_info` (C++20)

Identify a failed BBS update after explicit shutdown or carrier loss.

## Synopsis

```cpp
static std::optional<opendoors::writeback_info> writeback_info();
```

## Description

The owned `opendoors::writeback_info` contains `int code`,
`writeback_issue issue` (`none`, `stale`, `io`), `std::string path` and
`int system_error`. An empty path or zero system error means unavailable.

## Return value

The query gives `std::nullopt` until accounting finishes, including in
the exit hook. A completed result contains the same code as
[writeback_error](door-writeback_error.md). Zero includes skipped updates.
The category distinguishes a missing or changed host record from other
I/O errors. The path identifies the affected file, which can be the primary
even when writing a companion. The system error is the C runtime errno
when available.

## Errors

Keep the shutdown reason and the writeback diagnostic separately.
A disconnect can coincide with a failed return.

## Example

```cpp
if (auto result = opendoors::door::writeback_info(); result && result->code)
    std::cerr << result->path << " failed with " << result->code << '\n';
```

## See also

[Native accounting result](../api/od_get_writeback_info.md)
