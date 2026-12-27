# `od_exit()`

The OpenDoors program termination function

## Synopsis

```c
void od_exit(INT nErrorLevel, BOOL bTermCall);
```

When shutdown returns to the application, check [od_get_writeback_info](od_get_writeback_info.md)
for a separate drop-file error, including after carrier loss.

## Return value

N/A

## Description

Use this function whenever an initialized door is to terminate. Calling the C
`exit()` function directly bypasses OpenDoors cleanup. [`od_exit()`](od_exit.md) updates time
accounting, invokes the application's before-exit callback, rewrites supported
door-information files, closes the activity log, optionally disconnects the
caller, shuts down the kernel and communications objects, restores the local
display, and terminates the process with `nErrorLevel`.

On Unix, if initialization blocked `SIGHUP`, shutdown unblocks it on the
calling thread. Run shutdown on the initializing thread to restore that
thread's mask. Other signals are unaffected. A pending `SIGHUP` that standard I/O did not consume for
[`carrier loss`](od_carrier.md) can then run the host's handler or terminate
the process under the default disposition.
With [`DIS_SIGHUP`](../constants/session.md#dis_sighup) set at startup,
shutdown leaves the host's `SIGHUP` mask unchanged.

Failure of the activity log's final entry, flush, or close does not prevent the
remaining shutdown work and does not replace `nErrorLevel`. OpenDoors records
the logging diagnosis in
[`od_control.od_error`](../control/runtime.md#od_error) before continuing.
The same rule applies when a supported door-information file cannot be opened,
written, flushed, or closed. Failure to open the file records
[`ERR_FILEOPEN`](../constants/errors.md#err_fileopen); an output or close
failure records
[`ERR_GENERALFAILURE`](../constants/errors.md#err_generalfailure).

## Host updates

OpenDoors compares the original and final session fields and stages
changes in a sibling file. Unchanged text retains its spelling, padding
and line endings. Binary changes are bounded by the original record
length. Extension fields and opaque tails survive. This also prevents
a session-only name, baud rate or graphics override from changing an
unrelated host field. CHAIN.TXT and DOOR.SYS retain sub-minute balances
when minutes change.

The primary and any return target must still match their startup bytes
when checked before replacement. A mismatch stops the update. Coordinate
access through the launcher, since a separate writer can still race the
final check and rename. Use a private writable directory and regular
files. Unix rejects replacing symlinks. DOS uses sibling staging and
backup names and attempts rollback if the second rename fails. A failed
rollback may require recovery from the backup.

If `bTermCall` is [`TRUE`](../constants/general.md#true), OpenDoors treats the operation as termination of the
call. For a remote session it waits up to ten seconds for pending output,
lowers DTR or performs the equivalent disconnect operation supplied by the
active communications method, and waits up to five seconds for carrier
loss only if lowering DTR succeeded. It then raises DTR where supported. The BBS
can then perform its normal logoff processing. A value of [`FALSE`](../constants/general.md#false) leaves the
remote connection available for the BBS which launched the door.

If your program must always perform work before exiting, such as updating or
closing data files, install an
[`od_control.od_before_exit`](../control/customization.md#od_before_exit)
callback. OpenDoors invokes it even when the library initiates termination,
such as after the caller hangs up. The callback runs after OpenDoors has
calculated the caller's remaining and used time and restored the original
drop-file baud value, but before any door-information file is rewritten or
communications resource is closed. A recursive call to [`od_exit()`](od_exit.md) from that
callback is ignored.

Use [`od_get_exit_info()`](od_get_exit_info.md) in that callback or after a
returning shutdown to read the cause, errorlevel, hangup request, restored
minutes and session graphics flags. The snapshot precedes callback edits
and restoration of session-only overrides.

Only formats for which OpenDoors has a rewrite implementation are updated. For
the extended RemoteAccess and QuickBBS `EXITINFO.BBS` variants, the fields
available in that record are copied back. Several supported text formats are
rewritten from the values retained during initialization and the current
values in [`od_control`](../control/index.md). Fields which are written for
each format are identified individually in the control-structure reference.
When the system clock is unavailable or has moved backwards, OpenDoors retains
the existing used-time value. A primitive `EXITINFO.BBS` rewrite also retains
the time limit read from the BBS rather than deriving an adjustment from an
invalid elapsed interval; the remaining fields are still rewritten.

Setting [`DIS_INFOFILE`](../constants/session.md#dis_infofile) in
[`od_control.od_disable`](../control/customization.md#od_disable) before
initialization prevents both reading and later rewriting a door-information
file. Setting
[`od_control.od_noexit`](../control/customization.md#od_noexit) causes
[`od_exit()`](od_exit.md) to perform the complete OpenDoors shutdown and then return instead
of terminating the process. The application may continue doing work which does
not use OpenDoors. The library cannot initialize a second session. Calls that
check the session lifecycle return their neutral or failure value and set
[`ERR_GENERALFAILURE`](../constants/errors.md#err_generalfailure). The exported
[`od_control`](../control/index.md) object remains available for direct reads
by the host after shutdown. If a window handle remains outstanding,
[`od_window_remove()`](od_window_remove.md) releases it even though it
returns [`FALSE`](../constants/general.md#false) and leaves the screen alone.

The before-exit callback runs before OpenDoors decides whether
[`od_noexit`](../control/customization.md#od_noexit) applies, so it may set or
clear that field based on application state. If a callback or nested kernel
operation requests a returning shutdown, OpenDoors records the first request,
causes cooperative waits to stop, and defers resource destruction until the
outermost public API call unwinds. A request made during initialization is
likewise retained; initialization completes before the one shutdown sequence
begins.

On non-Windows text-mode targets, the local output window is reset to the full
80-by-25 display and the attribute is reset to grey on black. If
[`od_control.od_clear_on_exit`](../control/customization.md#od_clear_on_exit) is
[`TRUE`](../constants/general.md#true), the local display is cleared; otherwise the cursor is moved to the
upper-left corner. Platform display resources are then closed in either case.

If [`od_exit()`](od_exit.md) is called before any other OpenDoors function, it first calls
[`od_init()`](od_init.md) so that the resources and session information needed
for an orderly shutdown exist. The function normally does not return. It can
return when [`od_noexit`](../control/customization.md#od_noexit) is set, when a recursive exit is suppressed, when shutdown
is deferred to an outer API boundary, or when it is running as part of an
already active process-exit handler.

For application-managed files set [`DIS_WRITEBACK`](../constants/session.md#dis_writeback) before startup. This skips both binary and text file updates while preserving normal cleanup.

## Wildcat writeback

Without a companion, Wildcat DOOR.SYS uses the published 52-field
layout with the alias at field 36. Fields after 52 are extensions.
The original connection fields survive session overrides. Layouts
with comma-separated continuation lines still have the same limit of
64 physical lines.

When OpenDoors opens a [Wildcat companion file](../../guides/launcher-options.md#wildcat-companion-files)
at startup, it leaves `DOOR.SYS` unchanged. Only a complete companion
record enables writeback. OpenDoors preserves the 18-line `USERINFO.DAT`
layout or the original 18- or 19-line `SYSINFO.DAT` layout.

OpenDoors records the hangup decision from `bTermCall`. It restores
minutes withheld by a door time limit and adds back whole elapsed minutes
so the BBS can charge the caller for time spent in the door. For example,
if 25 minutes remain after two minutes of play, the companion receives 27.

The same [host update checks](#host-updates) apply to the companion.
A host edit during play causes refusal, even in a field OpenDoors would
otherwise leave untouched. A changed companion detected before writing
can return [`ERR_FILEOPEN`](../constants/errors.md#err_fileopen) (4). Other stages can return [`ERR_GENERALFAILURE`](../constants/errors.md#err_generalfailure) (8).
Use the [writeback diagnostic](od_get_writeback_info.md) to identify the
stale file even when the shutdown reason is carrier loss.

## Examples

The example below demonstrates a function which a door could execute when the user chooses to exit the door. This function will ask the user whether they wish to exit the door and return to the BBS, simply logoff of the BBS, or continue using the door. The example function will then call [`od_exit()`](od_exit.md) if the user wishes to exit the door, or return control to the function which called it, if the user does not wish to exit:

```c
void goodbye(void)
{
   char pressed;

   od_disp_str("You have chosen to exit this door.\n\r");
   od_disp_str("Do you wish to:\n\r");
   od_disp_str("      [R]eturn to the BBS\n\r");
   od_disp_str("      [L]og off the BBS\n\r");
   od_disp_str("      [C]ontinue using the door\n\r");

   for(;;)
   {
      pressed = od_get_key(TRUE);

      if(pressed == 'R' || pressed == 'r')
         od_exit(40, FALSE);

      if(pressed == 'L' || pressed == 'l')
         od_exit(41, TRUE);

      if(pressed == 'C' || pressed == 'c')
         return;
   }
}
```

## See also

[`od_init()`](od_init.md), [`od_set_dtr()`](od_set_dtr.md),
[Session lifecycle](../../guides/session-lifecycle.md)
