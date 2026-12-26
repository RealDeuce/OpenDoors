# `InspectDropFile` (Go)

Validate a caller file without starting a session or adopting a handle.

## Synopsis

```go
func InspectDropFile(path string, expected DropFormat) (*DropRecord, error)
```

## Description

Inspection preserves the original spelling, encoded bytes and account
identifier before clipping or case changes. The connection and endpoint
describe the source file before session overrides. See [Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller).

Pass `DropNone` for automatic recognition. Assign the returned pointer to
`ConfigEx.Record` to use it at startup. The saved record takes precedence
over path settings. Its storage is reclaimed with the last reference.

## Return value

An owned DropRecord. Read the decoded `Name()` and `Alias()` or take
detached copies with `NameBytes()` and `AliasBytes()`. The other accessors
are `Format()`, `Encoding()`, `Path()`, `ID()`, `Number()`, `Node()`,
`Connection()` and `Endpoint()`.

## Errors

Use `errors.As` with `*DropError`. Read `Kind`, `Path` and `Detail`.
Missing and I/O errors can wrap `*os.PathError` with the underlying
system error. Invalid, ambiguous or mismatched records match
`ErrInvalidParameter`.

## Example

```go
record, err := od.InspectDropFile("DOOR32.SYS", od.DropDoor32)
if err != nil { return err }
cfg := od.ConfigEx{Record: record}
return cfg.Run(play)
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller), [Config.Run](Config-Run.md)
