# `door::try_set_cursor` (C++20)

Try to move the cursor inside the current window.

## Synopsis

```cpp
bool try_set_cursor(int row, int column);
```

## Description

Use zero-based coordinates relative to the active output window. The
local console can shrink between measuring it and positioning the cursor.
If the target is outside the window or beyond AVATAR's index limit of 254,
the move is skipped. Recheck geometry on the next frame. A successful move
does not prevent later resizes.

## Return value

Returns `true` on success and `false` if the position does not fit.

## Errors

Negative coordinates and indices above 65534 throw `errc::invalid_argument`. A terminal without cursor support reports `errc::unsupported`.
Session errors still propagate.

## Example

```cpp
if (door.try_set_cursor(row, column)) door.print("Title");
```

## See also

[door::set_cursor](door-set_cursor.md), [Native cursor placement](../api/od_try_set_cursor.md)
