# `od_terminal_fits()`

Check configured dimensions.

## Synopsis

```c
BOOL od_terminal_fits(WORD columns, WORD rows);
```

## Description

Compare a positive rectangle with the configured columns and rows.
This includes the conventional 80 by 23 fallback. A smaller active
window can still constrain drawing.

## Return value

True when the rectangle fits.

## Errors

False after shutdown or with a zero dimension.

## Example

```c
if(od_terminal_fits(78, 22)) od_disp_str("Wide layout");
```

## See also

[Cursor support](od_supports_cursor.md)
