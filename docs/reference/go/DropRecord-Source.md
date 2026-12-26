# `DropRecord.Source` (Go)

Read the original fields from an inspected caller.

## Synopsis

```go
func (d *DropRecord) Source() (DropSource, error)
```

## Description

The snapshot uses the saved record even after the file has been removed.
Editing copies of the public fields has no effect on startup. Use launch
overrides to request changes. Preserve original units when interpreting
[source values](../types.md#toddropsource).

## Return value

A fresh DropSource with nil pointers for absent source fields.

## Errors

A missing record returns ErrInvalidParameter. Decoding errors propagate.

## Example

```go
source, err := record.Source()
if err != nil { return err }
if source.Baud != nil { fmt.Println(*source.Baud) }
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller)
