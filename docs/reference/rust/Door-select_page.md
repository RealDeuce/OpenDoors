# `Door::select_page` (Rust)

Choose from a single page of a larger result set.

## Synopsis

```rust
pub fn select_page(&mut self, items: &[&str], page: &ChoicePage,
    options: ReadOptions) -> Result<Option<(u32, bool)>>
```

Related types · [`ChoicePage`](types.md#choicepage) · [`ReadOptions`](types.md#readoptions)

## Description

Fetch one page in a stable order. Supply exactly the smaller of the
page size and the number of records remaining. The total fits an unsigned
32-bit count. The first index starts at zero or another multiple of the
page size (1 to 9). A final page can be short. Fit each label to one line.

The total may be a lower bound. Fetch up to one extra record, pass
only the visible labels and set the total to the first index plus the
number fetched, including the extra record. Recompute this on each
fetch. For eight visible rows starting at index 16, nine fetched rows
give a total of 25 and enable Next. Eight give 24 and hide Next. Handle
an empty result before calling the selector. Keep the ordering stable
between calls so absolute indices continue to identify the same records.

Use packed PC colors for labels and navigation. The previous attribute
returns before the wait. Plain terminals omit color changes. The previous,
next and quit legends are literal. Include spaces between legends. Their
keys remain P, N and Q. Escape also cancels. Keep the same absolute
deadline when fetching and showing another page. Fetch between calls
so database code needs no access to an active library callback.

## Return value

An absolute index paired with true for selection or false for navigation. Cancellation returns `None`.

## Errors

Invalid arguments or session end return an error.

## Example

```rust
let mut page = opendoors::ChoicePage::new(65538, 2);
page.first = 65536;
if let Some((index, false)) = d.select_page(&["Ada", "Jim"], &page, Default::default())? {
    page.first = index;
}
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
