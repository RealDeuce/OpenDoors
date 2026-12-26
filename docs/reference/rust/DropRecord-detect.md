# `DropRecord::detect` (Rust)

Read a caller file by its known format or search a directory in preference order.

## Synopsis

```rust
pub fn detect(path: impl AsRef<Path>, expected: Option<DropFileFormat>) -> Result<Self>
```

Related types · [`DropFileFormat`](types.md#dropfileformat) · [`DropRecord`](types.md#droprecord)

## Description

Use None for name detection or require a specific format. Directories must have one match.

## Return value

A saved record for DoorBuilder::drop_record.

## Errors

Match `Error::DropFile { kind, detail, path, source }` for a [DropIssue](types.md#dropissue) and a field or operation diagnostic.

## Example

```rust
let record = DropRecord::detect("door32.sys", None)?;
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller)
