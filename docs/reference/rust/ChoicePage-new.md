# `ChoicePage::new` (Rust)

Describe the first page of a numbered selection.

## Synopsis

```rust
pub fn new(total: u32, size: u16) -> Self
```

Related type · [`ChoicePage`](types.md#choicepage)

## Description

Use a stable record count and a page size from one through nine. The initial page starts at zero. Both attributes are 7.

## Return value

A page with built-in navigation text.

## Errors

Page parameters are checked when displayed.

## Example

```rust
let page = opendoors::ChoicePage::new(80_000, 8);
```

## See also

[Display a page](Door-select_page.md)
