# `Door.SupportsColor` (Go)

Check whether the session supports temporary colors.

## Synopsis

```go
func (d *Door) SupportsColor() (bool, error)
```

## Description

Reads the current ANSI and AVATAR flags without sending a terminal probe.
DOORDROP monochrome mode disables color.

## Return value

True when the operation is available.

## Errors

Use during an active session. The usual session ownership and lifetime checks apply.

## Example

```go
ok, err := d.SupportsColor()
```

## See also

[`PrintLiteral`](Door-PrintLiteral.md)
