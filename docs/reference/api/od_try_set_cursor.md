# `od_try_set_cursor()`

Try to position the cursor within the current output window.

## Synopsis

```c
BOOL od_try_set_cursor(INT nRow, INT nColumn);
```

## Description

Use this when a local console can shrink after measuring it. The function
uses the same one-based coordinates, local size synchronization and active
window as [od_set_cursor()](od_set_cursor.md). It clears the previous error
before attempting the move. If a positive coordinate exceeds the window or
AVATAR's single-byte range, it sends no cursor command. Measure the window
again before laying out the next frame. Later resizes can still occur.

## Return value

Returns [`TRUE`](../constants/general.md#true) on success. On
[`FALSE`](../constants/general.md#false), check
[od_control.od_error](../control/runtime.md#od_error).
[ERR_NONE](../constants/errors.md#err_none) means the position did not fit.

## Errors

Nonpositive coordinates still set [ERR_PARAMETER](../constants/errors.md#err_parameter).
Missing graphics support still sets [ERR_NOGRAPHICS](../constants/errors.md#err_nographics).
Other errors from cursor placement are retained.

## Example

```c
if(od_try_set_cursor(row, column))
   od_disp_str("Title");
else if(od_control.od_error != ERR_NONE)
   return FALSE;
```

## See also

[Terminal geometry](od_get_geometry.md), [Current position](od_get_cursor.md)
