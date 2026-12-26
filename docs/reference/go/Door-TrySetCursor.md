# `Door.TrySetCursor` (Go)

Try to move the cursor inside the current window.

## Synopsis

```go
func (d *Door) TrySetCursor(row, col int) (bool, error)
```

## Description

Use zero-based coordinates relative to the active output window. The
local console can shrink between measuring it and positioning the cursor.
If the target is outside the window or beyond AVATAR's index limit of 254,
the move is skipped. Recheck geometry on the next frame. A successful move
does not prevent later resizes.

## Return value

Returns `true, nil` on success and `false, nil` if the position does not fit.

## Errors

Coordinates outside 0 through 65535 report `ErrInvalidParameter`. OpenDoors checks the window bounds first. An in-bounds request without cursor support reports `ErrNoANSI`.
Session errors still propagate.

## Example

```go
placed, err := d.TrySetCursor(row, col)
if err != nil {
    return err
}
if placed {
    return d.Print("Title")
}
return nil
```

## See also

[Door.SetCursor](Door-SetCursor.md), [Native cursor placement](../api/od_try_set_cursor.md)
