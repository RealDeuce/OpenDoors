# `Terminal::fit_text` (Rust)

Fit a label to a fixed number of text cells.

## Synopsis

```rust
pub fn fit_text(text: &str, cells: usize) -> String
```

Related type · [`Terminal`](types.md#terminal)

## Description

The helper drops C0 controls and DEL, removes leading spaces and keeps
at most the requested number of CP437 cells. It trims trailing spaces
from the result. Each printable CP437 byte occupies one cell. Printable
parts of escape sequences remain visible. Use literal output to avoid
interpretation of color markup.
Characters outside CP437 are omitted. The result is ordinary Unicode
text for use with literal printing.

## Return value

A string of at most the specified width.

## Errors

A zero width produces an empty string.

## Example

```rust
let label = opendoors::Terminal::fit_text(user.display_name(), 18);
```

## See also

[Native text fitting](../api/od_fit_text.md)
