# `od_set_door_time_limit()`

Start, replace or clear a runtime door allowance.

## Synopsis

```c
BOOL od_set_door_time_limit(DWORD seconds, DWORD warningSeconds);
```

## Description

Start a fresh allowance from this call using the session clock. Pass
zero seconds to remove the allowance. The kernel issues one warning when
the remaining seconds first reach or fall below `warningSeconds`. Use
zero to disable it. A threshold at least as large as the allowance warns
on the next kernel check. A replacement starts a new warning interval.

The allowance keeps running during chat and waited-for child processes.
OpenDoors checks it during blocking input and paging and on return from a
child. Call [`od_kernel()`](od_kernel.md) during long computations.
[Suppressing output](od_enable_unsolicited_output.md) defers a warning
while time remains. It never delays expiry. The standard
[time message callback](../control/customization.md#od_time_msg_func)
receives the warning and expiry messages when output is enabled.

Expiry returns the caller to the BBS with the usual timeout
[errorlevel](../control/customization.md#od_errorlevel) and the distinct
[`OD_EXIT_DOOR_LIMIT`](../constants/session.md#od_exit_door_limit)
reason. This allowance does not change the chargeable minute counter,
withheld minutes or the host cutoff. Earlier host limits still apply.
Disabling ordinary minute timeouts does not disable this allowance.

For a limit measured from startup, set an [absolute session deadline](od_set_door_deadline.md).
You can [customize the messages](od_set_door_messages.md), [compare active limits](od_get_time_budget.md)
and [clear either form of deadline](od_clear_door_deadline.md).

## Return value

Returns [`TRUE`](../constants/general.md#true) on success and [`FALSE`](../constants/general.md#false) on failure.

## Errors

Before initialization or once shutdown starts the call fails with
[`ERR_GENERALFAILURE`](../constants/errors.md#err_generalfailure).
It does not initialize the library.

## Example

```c
if(!od_set_door_time_limit(1200, 300))
   return 1;
```

## See also

[`od_init()`](od_init.md), [`od_get_exit_info()`](od_get_exit_info.md)
