# `Door.try_set_cursor` (Python)

Try to move the cursor inside the current window.

## Synopsis

```python
door.try_set_cursor(row: int, column: int) -> bool
```

## Description

Use zero-based coordinates relative to the active output window. The
local console can shrink between measuring it and positioning the cursor.
If the target is outside the window or beyond AVATAR's index limit of 254,
the move is skipped. Recheck geometry on the next frame. A successful move
does not prevent later resizes.

## Return value

Returns `True` on success and `False` if the position does not fit.

## Errors

Coordinates must be integers in 0 through 65535. A terminal without cursor support raises `Unsupported`.
Session errors still propagate.

## Example

```python
if door.try_set_cursor(row, column):
    door.print("Title")
```

## See also

[Door.set_cursor](Door-set_cursor.md), [Native cursor placement](../api/od_try_set_cursor.md)
