# `od_sample_time()`

Read the effective budget and its session timestamp together.

## Synopsis

```c
INT od_sample_time(DWORD *seconds, DWORD *sample_seconds,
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

The same source and remaining seconds as the effective time query, plus the sample time. Unlimited time reports zero with a distinct source.

## Errors

Requires an active session. A null remaining-time pointer or unavailable session returns [`OD_TIME_ERROR`](../constants/session.md#od_time_error).

## Example

```c
DWORD remaining, at;
WORD ms;
INT source = od_sample_time(&remaining, &at, &ms);
```

## See also

[Budget rules](od_effective_time.md), [Sherlock](../../guides/porting-6.5.md#sherlock)
