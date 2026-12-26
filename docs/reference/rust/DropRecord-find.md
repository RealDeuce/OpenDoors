# `DropRecord::find` (Rust)

Read a caller file by its known format or search a directory in preference order.

## Synopsis

```rust
pub fn find(directory: impl AsRef<Path>, order: &[DropFileFormat]) -> Result<Self>
```

Related types · [`DropFileFormat`](types.md#dropfileformat) · [`DropRecord`](types.md#droprecord)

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

A saved record for DoorBuilder::drop_record.

## Errors

Match `Error::DropFile { kind, detail, path, source }` for a [DropIssue](types.md#dropissue) and a field or operation diagnostic.

## Example

```rust
let record = DropRecord::find(".", &[DropFileFormat::BbsDev, DropFileFormat::Door32])?;
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller)
