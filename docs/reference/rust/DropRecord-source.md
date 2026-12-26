# `DropRecord::source` (Rust)

Read the original fields from an inspected caller.

## Synopsis

```rust
pub fn source(&self) -> Result<DropSource>
```

Related types · [`DropRecord`](types.md#droprecord) · [`DropSource`](types.md#dropsource)

## Description

The snapshot uses the saved record even after the file has been removed.
Editing copies of the public fields has no effect on startup. Use launch
overrides to request changes. Preserve original units when interpreting
[source values](../types.md#toddropsource).

## Return value

An owned DropSource with None for absent fields.

## Errors

Invalid records or decoding failures return an error.

## Example

```rust
let source = caller.source()?;
if let Some(rate) = source.baud { println!("{rate}"); }
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller)
