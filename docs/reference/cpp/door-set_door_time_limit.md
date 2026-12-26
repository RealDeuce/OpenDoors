# `door::set_door_time_limit` (C++20)

Start, replace or clear a runtime door allowance.

## Synopsis

```cpp
void set_door_time_limit(std::chrono::seconds limit, std::chrono::seconds warning = {});
```

## Description

Start a fresh allowance measured from this call. Pass zero to clear it.
A positive warning requests one notification when that many seconds or
fewer remain. Both durations must be whole seconds from 0 to 4294967295.

The kernel checks the limit during input and paging. On expiry the
[shutdown snapshot](../api/od_get_exit_info.md) records `exit_reason::door_limit`.
The BBS balance continues to count down normally. An earlier host deadline
still wins.

## Return value

Returns `void`.

## Errors

Throws `opendoors::error` for an invalid duration or an ended session.

## Example

```cpp
using namespace std::chrono_literals;
d.set_door_time_limit(20min, 5min);
```

## See also

[`door::poll`](door-poll.md), [`od_set_door_time_limit()`](../api/od_set_door_time_limit.md)
