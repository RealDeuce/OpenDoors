# `od_select_page()`

Choose from a single page of a larger result set.

## Synopsis

```c
INT od_select_page(DWORD *index, const char *const *items, WORD count,
    const tODChoicePage *page, const tODReadOptions *options);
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

[`OD_READ_OK`](../constants/input.md#od_read_ok) stores the absolute selected index. [`OD_READ_PAGE`](../constants/input.md#od_read_page) stores the new starting index. Cancellation returns [`OD_READ_CANCELLED`](../constants/input.md#od_read_cancelled).

## Errors

The function requires an active session. Invalid arguments set the parameter error.

## Example

```c
tODChoicePage p = {65536, 65538, 2, 7, 14, "< P ", NULL, "Q"};
tODReadOptions options = {0};
const char *items[] = {"Ada", "Jim"};
DWORD index;
int rc = od_select_page(&index, items, 2, &p, &options);
if(rc == OD_READ_PAGE) p.first = index;
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
