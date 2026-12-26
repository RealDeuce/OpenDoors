# `FindDropFile` (Go)

Read a caller file by its known format or search a directory in preference order.

## Synopsis

```go
func FindDropFile(directory string, order ...DropFormat) (*DropRecord, error)
```

## Description

Search ranks recognized filenames by the first matching format.
GAP, Wildcat and DoorWay share DOOR.SYS. The first of those formats
in the list ranks the filename. The parsed layout can match any
requested format. For example, requesting GAP then Wildcat accepts
a Wildcat file. Requesting only GAP rejects it. A duplicate at the
winning rank, malformed record or read error stops the search. An explicit read accepts any
basename and validates the requested layout. A nonstandard DORINFO
filename supplies no node.

## Return value

A saved caller for ConfigEx.Record.

## Errors

Use `errors.As` with `*DropError`. Read `Kind`, `Path` and `Detail`.
Missing and I/O errors can wrap `*os.PathError` with the underlying
system error. Invalid, ambiguous or mismatched records match
`ErrInvalidParameter`.

## Example

```go
record, err := od.FindDropFile(".", od.DropBBSDev, od.DropDoor32)
if err != nil { return err }
return (od.ConfigEx{Record: record}).Run(play)
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller)
