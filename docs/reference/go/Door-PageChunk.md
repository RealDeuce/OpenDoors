# `Door.PageChunk` (Go)

Display part of a text stream through the next page boundary.

## Synopsis

```go
func (d *Door) PageChunk(page *Pager, data []byte) (int, error)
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
[Finish the stream](Door-FinishPage.md) before changing
output sources or waiting for input if a final bare CR must be visible.
This lets Telnet send even a split CRLF as one pair.

## Return value

Number of input bytes consumed. Zero on nonempty input means pause.
Retry the unconsumed bytes after updating the page state.

## Errors

Counts must fit a signed 32-bit native length. Session errors propagate.

## Example

```go
page := od.Pager{Rows: 20, Lines: 2}
for len(data) > 0 {
    n, err := d.PageChunk(&page, data)
    if err != nil { return err }
    if n == 0 {
        key, err := d.Pause("More?", false, od.ReadOptions{})
        if err != nil || key == 'q' { return err }
        page.Lines = 0
        if key == '=' { page.Rows = 0 }
    }
    data = data[n:]
}
if err := d.FinishPage(&page); err != nil { return err }
```

## See also

[Pause for a key](Door-Pause.md)
