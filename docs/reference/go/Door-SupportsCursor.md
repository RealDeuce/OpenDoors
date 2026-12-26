# `Door.SupportsCursor` (Go)

Check whether the session supports cursor positioning.

## Synopsis

```go
func (d *Door) SupportsCursor() (bool, error)
```

## Description

Reads the current ANSI and AVATAR flags without sending a terminal probe.
A monochrome graphics session can still position the cursor.

## Return value

True when the operation is available.

## Errors

Use during an active session. The usual session ownership and lifetime checks apply.

## Example

```go
ok, err := d.SupportsCursor()
```

## See also

[`PrintLiteral`](Door-PrintLiteral.md)
