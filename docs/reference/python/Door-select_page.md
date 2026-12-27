# `Door.select_page` (Python)

Choose from a single page of a larger result set.

## Synopsis

```python
def select_page(self, items: Sequence[str], page: ChoicePage, *,
                deadline: timedelta | None = None) -> Selection | None:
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

Cancellation returns `None`. A [Selection](types.md#selection) has an
absolute `index` and a `selected` flag. Both navigation and selection
produce truthy tuples. Check `result is None` for cancellation, then
`result.selected` before acting on the record. Tuple unpacking still works.

## Errors

Invalid values or session end raise an exception.

## Example

```python
first, size = 0, 8
while True:
    labels = fetch_labels(first, size + 1)
    if not labels:
        break
    page = ChoicePage(total=first + len(labels), first=first, size=size,
                      prompt_attribute=14, quit="[Q] Back")
    result = door.select_page(labels[:size], page)
    if result is None:
        break
    if result.selected:
        play(result.index)
        break
    first = result.index
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
