# `DropRecord::inspect` (Rust)

Validate a caller file without starting a session or adopting a handle.

## Synopsis

```rust
pub fn inspect(path: impl AsRef<Path>, expected: Option<DropFileFormat>) -> Result<Self>
```

Related types · [`DropFileFormat`](types.md#dropfileformat) · [`DropRecord`](types.md#droprecord)

## Description

This is an alias for [detect](DropRecord-detect.md). Prefer `detect` for
name-based discovery, [read](DropRecord-read.md) for a specified format and
[find](DropRecord-find.md) for ordered directory search.

Inspection preserves the original spelling, encoded bytes and account
identifier before clipping or case changes. The connection and endpoint
describe the source file before session overrides. See [Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller). Use None to accept any supported source.

## Return value

An owned DropRecord. Clones share the immutable native record.

## Errors

As with `detect`, inspect `Error::DropFile { kind, detail, path, source }` for the category, diagnostic, candidate and optional I/O error.

## Example

```rust
let caller = DropRecord::inspect("DOOR32.SYS", Some(DropFileFormat::Door32))?;
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller), [DoorBuilder::drop_record](DoorBuilder-drop_record.md)
