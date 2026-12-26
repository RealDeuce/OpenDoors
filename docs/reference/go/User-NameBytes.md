# `User.NameBytes` (Go)

Read the exact caller-name bytes used by legacy records.

## Synopsis

```go
func (u User) NameBytes() []byte
```

## Description

These bytes represent the current user field before decoding for display.
They include startup normalization and later edits. Use the inspected
record for the original encoded spelling. Keep using the current field
when matching a [Vote record](../../guides/examples.md#vote) saved that way.

## Return value

A new byte slice. Mutating it cannot change the caller.

## Errors

This is an infallible snapshot accessor. It does not refresh the caller.

## Example

Read a snapshot using `d`.

```go
u, err := d.User()
if err != nil {
    return err
}
name := u.NameBytes()
return d.Printf("Record key length: %d\n", len(name))
```

## See also

[`Door.User`](Door-User.md),
[`UserID.Bytes`](UserID-Bytes.md),
[Go errors](index.md#errors)
