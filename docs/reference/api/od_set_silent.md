# `od_set_silent()`

Change silent mode during an active session.

## Synopsis

```c
BOOL od_set_silent(BOOL silent);
```

## Description

Pass [`TRUE`](../constants/general.md#true) to suppress local presentation and operator commands that honor
[`od_control.od_silent_mode`](../control/runtime.md#od_silent_mode).
Pass [`FALSE`](../constants/general.md#false) to allow them again. Caller communication continues.

The setter does not rerun startup, prompt for a name, open a display omitted
at startup or close an existing window. To show the caller locally later,
start with a local display available.

## Return value

Returns [`TRUE`](../constants/general.md#true) on success and [`FALSE`](../constants/general.md#false) on failure.

## Errors

Before initialization or once shutdown starts the call fails with
[`ERR_GENERALFAILURE`](../constants/errors.md#err_generalfailure).
It does not initialize the library.

## Example

```c
BOOL previous = od_control.od_silent_mode;
if(od_set_silent(TRUE))
{
   /* Handle caller activity privately. */
   od_set_silent(previous);
}
```

## See also

[`od_init()`](od_init.md), [`od_get_exit_info()`](od_get_exit_info.md)
