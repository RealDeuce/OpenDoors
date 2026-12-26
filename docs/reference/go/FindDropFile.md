# `FindDropFile` (Go)

Read a caller file by its known format or search a directory in preference order.

## Synopsis

```go
func FindDropFile(directory string, order ...DropFormat) (*DropRecord, error)
```

## Description

Search considers only recognized filenames. The first format with a
match wins. A duplicate, malformed record or read error stops the search
even if a later format has a usable file. An explicit read accepts any
basename and validates the requested layout. A nonstandard DORINFO
filename supplies no node.

## Return value

A saved caller for ConfigEx.Record.

## Errors

Use errors.As with *DropError. Kind is DropMissing, DropAmbiguous, DropMismatch, DropInvalid or DropIO. Detail retains the diagnostic. The error unwraps to ErrInvalidParameter.

## Example

```go
record, err := od.FindDropFile(".", od.DropBBSDev, od.DropDoor32)
if err != nil { return err }
return (od.ConfigEx{Record: record}).Run(play)
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller)
