# `door::select_page` (C++20)

Choose from a single page of a larger result set.

## Synopsis

```cpp
std::optional<std::pair<std::uint32_t, bool>> door::select_page(
    std::span<const std::string_view> items, const choice_page& page, read_options options = {});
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

An absolute index paired with true for selection or false for navigation. Cancellation returns an empty optional.

## Errors

Invalid arguments or session end throw `error`.

## Example

```cpp
opendoors::choice_page page{65536, 65538, 2, 7, 14};
std::string_view items[]{"Ada", "Jim"};
auto result = d.select_page(items, page);
if (result && !result->second) page.first = result->first;
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
