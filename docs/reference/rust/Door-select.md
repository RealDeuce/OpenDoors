# `Door::select` (Rust)

Choose an item from numbered pages on any terminal.

## Synopsis

```rust
pub fn select(&mut self, items: &[&str], page_size: usize,
    options: ReadOptions) -> Result<Option<usize>>
```

Related type · [`ReadOptions`](types.md#readoptions)

## Description

Supply 1 to 65535 literal labels and a page size from 1 to 9.
Keep each label on one line. Fit untrusted names to printable cells first.
Numbering starts at 1 on each page. N and P move between pages when
available. Unavailable choices are ignored. Q and Escape cancel.

Only the absolute session deadline and pending CRLF state apply from
the read options. Input is silent. The kernel continues servicing the session.

Use [one page at a time](Door-select_page.md) for larger collections or custom navigation text and colors.

## Return value

Returns the zero-based index in the original sequence. Cancellation returns None.

## Errors

Expiry reports `Error::Timeout`. Invalid parameters and session failures are errors.

## Example

```rust
if let Some(i) = d.select(&["Ada", "Rene"], 9, ReadOptions::default())? {
    challenge(i);
}
```

## See also

[Pause](Door-pause.md)
