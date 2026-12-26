# `door::effective_time` (C++20)

Query the shortest active time limit.

## Synopsis

```cpp
time_budget effective_time() const;
```

## Description

Read the current balance and deadlines without polling or changing
the caller's balance. Remaining time rounds up to seconds. Whole-second
ties favor the host, then the minute balance, then the runtime deadline.
A startup cap is reported while minutes are withheld. A disabled minute
timeout is omitted. A deadline-free launcher with the maximum counter
has unlimited time unless another limit applies. Unlimited returns zero
with a distinct source. Inactivity is independent of this budget.

See the [source definitions](../constants/session.md#effective-time).
This is a snapshot. Operator adjustments and later clock ticks can change
the next result.

## Return value

A `time_budget` with `remaining` and `source`. The `time_source` values are `unlimited`, `bbs`, `startup`, `host` and `door`.

## Errors

Invalid arguments or session end throw `error`.

## Example

```cpp
auto budget = d.effective_time();
```

## See also

[Door allowances](../api/od_set_door_time_limit.md), [Sherlock example](../../guides/porting-6.5.md#sherlock)
