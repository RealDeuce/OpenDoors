# `door::page_chunk` (C++20)

Display part of a text stream through the next page boundary.

## Synopsis

```cpp
std::size_t page_chunk(pager& page, std::string_view bytes);
```

## Description

Supply counted CP437 bytes from a file or memory. Reuse the page state
across chunks. Initialize rows to the page height and lines to the number
already used by a header. Start all other fields at zero.

LF and CRLF each finish a line, even across chunks. A bare CR keeps its
cursor effect. Form feed ends the page without displaying the byte.
Automatic screen wrapping does not count. Pre-wrap long lines as needed.
A full page asks for a decision only when there is more input.

On a pause, run the application's continuation handler outside the native
call. Reset lines for another page, set rows to zero for nonstop (including
across form feeds), or discard the remainder to abort. A custom prompt
can use an absolute deadline. The door time limit still applies.

A chunk ending in CR now defers that byte until more data arrives.
[Finish the stream](door-finish_page.md) before changing
output sources or waiting for input if a final bare CR must be visible.
This lets Telnet send even a split CRLF as one pair.

## Return value

Number of input bytes consumed. Zero on nonempty input means pause.
Retry the unconsumed bytes after updating the page state.

## Errors

Counts must fit a signed 32-bit native length. Session errors propagate.

## Example

```cpp
opendoors::pager page{20, 2};
while (!bytes.empty()) {
    if (auto n = d.page_chunk(page, bytes)) bytes.remove_prefix(n);
    else {
        auto key = d.pause("More?");
        if (key == U'q') break;
        page.lines = 0;
        if (key == U'=') page.rows = 0;
    }
}
d.finish_page(page);
```

## See also

[Pause for a key](door-pause.md)
