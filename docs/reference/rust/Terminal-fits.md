# `Terminal::fits` (Rust)

Check configured dimensions.

## Synopsis

```rust
pub fn fits(&self, columns: u16, rows: u16) -> bool
```

Related type · [`Terminal`](types.md#terminal)

## Description

Compare a positive rectangle with the configured columns and rows.
This includes the conventional 80 by 23 fallback. A smaller active
window can still constrain drawing.

## Return value

True when the rectangle fits.

## Errors

No session access or error result.

## Example

```rust
let wide = terminal.fits(78, 22);
```

## See also

[Terminal snapshot](Door-terminal.md)
