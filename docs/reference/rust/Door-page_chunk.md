# `Door::page_chunk` (Rust)

Display part of a text stream through the next page boundary.

## Synopsis

```rust
pub fn page_chunk(&mut self, page: &mut Pager, bytes: &[u8]) -> Result<usize>
```

Related type · [`Pager`](types.md#pager)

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
[Finish the stream](Door-finish_page.md) before changing
output sources or waiting for input if a final bare CR must be visible.
This lets Telnet send even a split CRLF as one pair.

## Return value

Number of input bytes consumed. Zero on nonempty input means pause.
Retry the unconsumed bytes after updating the page state.

## Errors

Counts must fit a signed 32-bit native length. Session errors propagate.

## Example

```rust
let mut page = Pager { rows: 20, lines: 2, ..Default::default() };
let mut rest = data.as_slice();
while !rest.is_empty() {
    let n = d.page_chunk(&mut page, rest)?;
    if n == 0 {
        match d.pause("More?", opendoors::PauseOptions::default())? {
            'q' => break,
            '=' => page.rows = 0,
            _ => {}
        }
        page.lines = 0;
    }
    rest = &rest[n..];
}
d.finish_page(&mut page)?;
```

## See also

[Pause for a key](Door-pause.md)
