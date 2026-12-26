# `Door.PrintLiteral` (Go)

Display literal text in a temporary color where available.

## Synopsis

```go
func (d *Door) PrintLiteral(text string, fg, bg Color) error
```

## Description

The usual CP437 conversion policy applies before output. As in Print, bare LF becomes CR LF.
Percent signs and color markup pass through literally. Control characters
still have their terminal effects. The previous text attribute is restored
after the write. If it was unknown, the library selects light gray on black
(attribute 7). Monochrome and plain callers receive just the text.

## Return value

Nil on success. Delivery to the remote terminal is unconfirmed.

## Errors

Session and text conversion errors are reported as for ordinary printing.

## Example

```go
if err := d.PrintLiteral("100%", od.Yellow, od.Black); err != nil { return err }
```

## See also

[`SupportsColor`](Door-SupportsColor.md), [`SupportsCursor`](Door-SupportsCursor.md)
