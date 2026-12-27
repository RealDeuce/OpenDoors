# `Door.PrintBatch` (Go)

Display literal text runs with one color restoration.

## Synopsis

```go
func (d *Door) PrintBatch(runs []LiteralRun) error
```

## Description

Pair each run with a PC attribute (background in the high nibble,
foreground in the low nibble). Empty runs have no effect. On plain
terminals the same text appears without color codes. No format strings
or color markup are interpreted. As with ordinary literal output, keep
terminal control characters out of untrusted labels.

All runs are prepared before display. Adjacent runs with matching colors
share the same attribute. At the end the previous color returns, or
light gray on black if unknown. Supply complete line endings within a
run. The call is synchronous. Subsequent prompts can use normal input
operations without an extra batch flush.

## Return value

Nil on success.

## Errors

Returns an error for invalid arguments or an ended session.

## Example

```go
return d.PrintBatch([]od.LiteralRun{{Text: "Price ", Attribute: 2}, {Text: "$5", Attribute: 14}})
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
