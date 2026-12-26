# `LocalTerminal.Size` (Go)

Measure the local editor.

## Synopsis

```go
func (t *LocalTerminal) Size() (int, int, error)
```

## Description

Measure the active editor viewport. Resize can change these values between calls.

## Return value

Columns and rows in that order.

## Errors

Returns an error if measurement fails.

## Example

```go
columns, rows, err := t.Size()
```

## See also

[Standalone terminals](../../development/terminal-services.md)
