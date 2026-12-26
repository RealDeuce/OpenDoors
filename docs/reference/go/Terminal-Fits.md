# `Terminal.Fits` (Go)

Check configured dimensions.

## Synopsis

```go
func (t Terminal) Fits(columns, rows int) bool
```

## Description

Compare a positive rectangle with the configured columns and rows.
This includes the conventional 80 by 23 fallback. A smaller active
window can still constrain drawing.

## Return value

True when the rectangle fits.

## Errors

No session access or error result.

## Example

```go
wide := terminal.Fits(78, 22)
```

## See also

[Terminal snapshot](Door-Terminal.md)
