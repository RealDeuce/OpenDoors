# `od_page_chunk()`

Display part of a text stream through the next page boundary.

## Synopsis

```c
INT od_page_chunk(tODPager *page, const char *data, INT size);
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
[Finish the stream](od_finish_page.md) before changing
output sources or waiting for input if a final bare CR must be visible.
This lets Telnet send even a split CRLF as one pair.

## Return value

Number of input bytes consumed. Zero on nonempty input means pause.
Retry the unconsumed bytes after updating the page state.

## Errors

A negative size, missing state, null nonempty buffer or inactive session returns -1.

## Example

```c
tODPager page = {20, 2, 0};
tODReadOptions o = {0};
DWORD key;
char data[512];
int n, size, at;
while((size = (int)fread(data, 1, sizeof(data), fp)) > 0)
{
   for(at = 0; at < size; at += n)
   {
      n = od_page_chunk(&page, data + at, size - at);
      if(n < 0) return;
      if(n) continue;
      if(od_pause(&key, "More?", FALSE, &o) != OD_READ_OK || key == 'q') return;
      page.lines = 0;
      if(key == '=') page.rows = 0;
   }
}
if(!od_finish_page(&page)) return;
```

## See also

[Pause for a key](od_pause.md)
