# `Door.select_page` (Python)

Choose from a single page of a larger result set.

## Synopsis

```python
def select_page(self, items: Sequence[str], page: ChoicePage, *,
                deadline: timedelta | None = None) -> tuple[int, bool] | None:
```

## Description

Fetch one page in a stable order. Supply exactly the smaller of the
page size and the number of records remaining. The total fits an unsigned
32-bit count. The first index starts at zero or another multiple of the
page size (1 to 9). A final page can be short. Fit each label to one line.

Use packed PC colors for labels and navigation. The previous attribute
returns before the wait. Plain terminals omit color changes. The previous,
next and quit legends are literal. Include spaces between legends. Their
keys remain P, N and Q. Escape also cancels. Keep the same absolute
deadline when fetching and showing another page. Fetch between calls
so database code needs no access to an active library callback.

## Return value

An absolute index paired with `True` for selection or `False` for navigation. Cancellation returns `None`.

## Errors

Invalid values or session end raise an exception.

## Example

```python
page = ChoicePage(total=total, size=8, prompt_attribute=14, quit="[Q] Back")
while True:
    labels = fetch_labels(page.first, page.size)
    result = door.select_page(labels, page)
    if result is None:
        break
    index, selected = result
    if selected:
        play(index)
        break
    page.first = index
```

## See also

[Porting guide](../../guides/porting-6.5.md)
