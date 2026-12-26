# `od_get_time()`

Returns elapsed time for the current OpenDoors session.

## Synopsis

```c
void od_get_time(DWORD *pdwSeconds, WORD *pwMilliseconds);
```

## Description

[`od_get_time()`](od_get_time.md) returns a zero-based time measured from the
start of [`od_init()`](od_init.md). `pdwSeconds` receives whole seconds and
`pwMilliseconds` receives the fractional part, from 0 through 999. Either
pointer may be null when that component is not needed, but they may not both
be null.

Unix uses the monotonic clock and Windows accumulates elapsed uptime
ticks. Setting the calendar clock forward or backward leaves the session
clock unchanged on these systems. The Windows counter handles wrap when
sampled at least once per 49.7 days. Resolution and the treatment of
system suspend depend on the platform.

DOS uses the date and time services, normally advancing in roughly 55 ms
steps. Forward clock corrections advance session time on DOS. A backward
correction holds the previous value until the clock catches up.

Input timestamps, session deadlines and deductions from the minute
counter use this clock. Time suspended during operator chat or a
waited-for program also uses elapsed seconds. An absolute BBSDEV cutoff
still checks civil time on every kernel pass.

Calling this function initializes OpenDoors if necessary. Calling it after
the session has completed follows the ordinary public-entry lifecycle rules.

## Return value

The function returns no value. Passing two null pointers sets
[`od_control.od_error`](../control/runtime.md#od_error) to
[`ERR_PARAMETER`](../constants/errors.md#err_parameter).

## Example

```c
DWORD seconds;
WORD milliseconds;

od_get_time(&seconds, &milliseconds);
od_printf("Session time: %lu.%03u\r\n",
    (unsigned long)seconds, (unsigned)milliseconds);
```

## See also

[`od_get_input_until()`](od_get_input_until.md), [`od_sleep()`](od_sleep.md),
[`od_init()`](od_init.md)
