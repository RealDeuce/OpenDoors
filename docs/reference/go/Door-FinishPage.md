# `Door.FinishPage` (Go)

Finish paginated output.

## Synopsis

```go
func (d *Door) FinishPage(page *Pager) error
```

## Description

Pass the same pager used for the last chunk. A trailing carriage return
moves the cursor once. No additional prompt or newline is emitted, even
on a full page. Repeated calls are harmless. The line count is preserved.

## Return value

Nil on success.

## Errors

Returns an error for invalid arguments or an ended session.

## Example

```go
if err := d.FinishPage(&page); err != nil { return err }
```

## See also

[Page text](Door-PageChunk.md)
