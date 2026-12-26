# `Door::try_set_cursor` (Rust)

Try to move the cursor inside the current window.

## Synopsis

```rust
pub fn try_set_cursor(&mut self, row: u16, column: u16) -> Result<bool>
```

## Description

Use zero-based coordinates relative to the active output window. The
local console can shrink between measuring it and positioning the cursor.
If the target is outside the window or beyond AVATAR's index limit of 254,
the move is skipped. Recheck geometry on the next frame. A successful move
does not prevent later resizes.

## Return value

Returns `Ok(true)` on success and `Ok(false)` if the position does not fit.

## Errors

A terminal without cursor support reports `Error::NoAnsi`.
Session errors still propagate.

## Example

```rust
if door.try_set_cursor(row, column)? {
    door.print("Title")?;
}
```

## See also

[Door::set_cursor](Door-set_cursor.md), [Native cursor placement](../api/od_try_set_cursor.md)
