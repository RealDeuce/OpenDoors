# `od_get_input_time()`

Copy the queue timestamp of the event just read.

## Synopsis

```c
void od_get_input_time(DWORD *seconds, WORD *milliseconds);
```

## Description

Call immediately after a successful event read and before another input
operation, including an unsuccessful poll. Save the timestamp alongside
the event if you buffer it for later. The timestamp uses the session
clock and refers to the final byte of a complete key. Zero is a valid
time at startup. Either output may be null.

## Return value

None. The function leaves the input queue and diagnostic state unchanged.

## Errors

There is no validity check. Only use this value after a successful read.

## Example

```c
tODInputEvent event;
DWORD seconds;
WORD milliseconds;
if(od_get_input(&event, 500, GETIN_RAWCTRL))
   od_get_input_time(&seconds, &milliseconds);
```

## See also

[`od_poll_input()`](od_poll_input.md), [`od_get_time()`](od_get_time.md)
