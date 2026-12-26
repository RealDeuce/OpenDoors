# `DropRecord::read` (Rust)

Read a caller file by its known format.

## Synopsis

```rust
pub fn read(path: impl AsRef<Path>, format: DropFileFormat) -> Result<Self>
```

Related types · [`DropFileFormat`](types.md#dropfileformat) · [`DropRecord`](types.md#droprecord)

## Description

Pass a file path with any basename. The reader checks the supplied layout.
For a directory, use [find](DropRecord-find.md).

## Return value

A saved record for DoorBuilder::drop_record.

## Errors

Match `Error::DropFile { kind, detail, path, source }` for a [DropIssue](types.md#dropissue) and a field or operation diagnostic.

## Example

```rust
let record = DropRecord::read("caller.data", DropFileFormat::BbsDev)?;
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller)
