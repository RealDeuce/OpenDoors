# `door::exit_info` (C++20)

Read the saved shutdown snapshot.

## Synopsis

```cpp
static std::optional<opendoors::exit_info> exit_info() noexcept;
```

## Description

The static accessor returns a copy of `opendoors::exit_info` even after
the door object has been destroyed. The fields are `reason` (an `exit_reason`),
`errorlevel`, `hangup`, `minutes_remaining`, `ansi` and `rip`. The causes are
`explicit_exit`, `carrier_lost`, `hangup`, `time_expired`, `inactivity`,
`return_to_bbs` and `door_limit`.

The [snapshot](../types.md#todexitinfo) records the cause separately from
the requested errorlevel. It captures remaining minutes after restoring
withheld time and the session graphics flags before exit hooks or drop-file
restoration. The hangup flag records a disconnect request. Carrier loss alone
does not set it.

## Return value

Returns `std::nullopt` until shutdown starts. The snapshot remains available after cleanup.

## Errors

Reading the saved value cannot fail and does not reenter the session.

## Example

```cpp
if (auto info = opendoors::door::exit_info())
    std::cerr << info->minutes_remaining << " minutes left\n";
```

## See also

[Writeback result](door-writeback_error.md)

[`door::poll`](door-poll.md), [`od_get_exit_info()`](../api/od_get_exit_info.md)
