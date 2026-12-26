# `DropRecord::read` (Rust)

Read a caller file by its known format or search a directory in preference order.

## Synopsis

```rust
pub fn read(path: impl AsRef<Path>, format: DropFileFormat) -> Result<Self>
```

Related types · [`DropFileFormat`](types.md#dropfileformat) · [`DropRecord`](types.md#droprecord)

## Description

Search considers only recognized filenames. The first format with a
match wins. A duplicate, malformed record or read error stops the search
even if a later format has a usable file. An explicit read accepts any
basename and validates the requested layout. A nonstandard DORINFO
filename supplies no node.

## Return value

A saved record for DoorBuilder::drop_record.

## Errors

Match `Error::DropFile { kind, detail }` for a [DropIssue](types.md#dropissue) and a field or operation diagnostic.

## Example

```rust
let record = DropRecord::read("caller.data", DropFileFormat::BbsDev)?;
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller)
