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
the exit hook. A completed result includes the native status code. Zero includes skipped updates.
The category distinguishes a missing or changed host record from other
I/O errors. The path identifies the affected file, which can be the primary
even when writing a companion. The system error is the C runtime errno
when available.

## Errors

Keep the shutdown reason and the writeback diagnostic separately.
A disconnect can coincide with a failed return.

## Example

After handling a session-ending exception or returning from `finish()`,
check both outcomes independently. Automatic carrier detection lets the
kernel finish pending input and record carrier loss. If you disable it
and handle `errc::disconnected` yourself, the snapshot reflects how you
subsequently closed the session. If cleanup also fails, inspect
`cleanup_error::application()` for the original exception.

```cpp
auto session = opendoors::door::exit_info();
if (session && session->reason == opendoors::exit_reason::carrier_lost)
    std::cerr << "Caller disconnected\n";

auto result = opendoors::door::writeback_info();
if (result && result->code)
    std::cerr << result->path << " failed (issue " << static_cast<int>(result->issue)
              << ", native " << result->code << ", errno " << result->system_error << ")\n";
```

## See also

[Native accounting result](../api/od_get_writeback_info.md)
