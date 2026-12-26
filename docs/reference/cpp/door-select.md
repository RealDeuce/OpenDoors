# `door::select` (C++20)

Choose an item from numbered pages on any terminal.

## Synopsis

```cpp
std::optional<std::size_t> select(std::span<const std::string_view> items,
    std::size_t page_size = 9, read_options options = {});
```

## Description

Supply 1 to 65535 literal labels and a page size from 1 to 9.
Keep each label on one line. Fit untrusted names to printable cells first.
Numbering starts at 1 on each page. N and P move between pages when
available. Unavailable choices are ignored. Q and Escape cancel.

Only the absolute session deadline and pending CRLF state apply from
the read options. Input is silent. The kernel continues servicing the session.

Use [one page at a time](door-select_page.md) for larger collections or custom navigation text and colors.

## Return value

Returns the zero-based index in the original sequence. Cancellation returns an empty optional.

## Errors

Expiry reports `errc::timeout`. Invalid parameters and session failures are errors.

## Example

```cpp
std::string_view labels[]{"Ada", "Rene"};
if (auto i = d.select(labels)) challenge(*i);
```

## See also

[Pause](door-pause.md)
