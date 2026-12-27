# `Door.SelectPage` (Go)

Choose from a single page of a larger result set.

## Synopsis

```go
func (d *Door) SelectPage(items []string, p ChoicePage, o ReadOptions) (uint32, bool, error)
```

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

An absolute index and true for selection or false for navigation. Cancellation reports `ErrCancelled`. Empty navigation legends use the defaults.

## Errors

Returns an error for invalid arguments or an ended session.

## Example

```go
p := od.ChoicePage{First: 65536, Total: 65538, Size: 2, LabelAttribute: 7, PromptAttribute: 14}
index, selected, err := d.SelectPage([]string{"Ada", "Jim"}, p, od.ReadOptions{})
if err == nil && !selected { p.First = index }
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
