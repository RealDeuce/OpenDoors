# `Door.Select` (Go)

Choose an item from numbered pages on any terminal.

## Synopsis

```go
func (d *Door) Select(items []string, pageSize int, o ReadOptions) (int, error)
```

## Description

Supply 1 to 65535 literal labels and a page size from 1 to 9.
Keep each label on one line. Fit untrusted names to printable cells first.
Numbering starts at 1 on each page. N and P move between pages when
available. Unavailable choices are ignored. Q and Escape cancel.

Only the absolute session deadline and pending CRLF state apply from
the read options. Input is silent. The kernel continues servicing the session.

Use [one page at a time](Door-SelectPage.md) for larger collections or custom navigation text and colors.

## Return value

Returns the zero-based index in the original sequence. Cancellation returns ErrCancelled.

## Errors

Expiry reports `ErrTimeout`. Invalid parameters and session failures are errors.

## Example

```go
i, err := d.Select([]string{"Ada", "Rene"}, 9, od.ReadOptions{})
if err == nil { challenge(i) }
```

## See also

[Pause](Door-Pause.md)
