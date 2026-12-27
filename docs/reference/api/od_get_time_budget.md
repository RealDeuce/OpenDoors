# `od_get_time_budget()`

Read the effective budget and its session timestamp together.

## Synopsis

```c
INT od_get_time_budget(DWORD *seconds, DWORD *sample_seconds,
    WORD *sample_milliseconds);
```

## Description

The timestamp is the elapsed session time used to compare active limits.
The remaining duration rounds up to whole seconds. Adding that duration to
the timestamp can overshoot a precise deadline by less than one second.
Use the original deadline for enforcement. Civil BBS deadlines still use
wall time. Sampling does not poll the kernel or consume time.

Supply `seconds`. The two optional timestamp outputs give elapsed whole
seconds and the fractional part in milliseconds (0 through 999).

## Return value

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

## Errors

Requires an active session. A null remaining-time pointer or unavailable session returns [`OD_TIME_ERROR`](../constants/session.md#od_time_error).

## Example

```c
DWORD remaining, at;
WORD ms;
INT source = od_get_time_budget(&remaining, &at, &ms);
```

## See also

[Session deadline example](../../guides/common-tasks.md#set-a-session-deadline)
