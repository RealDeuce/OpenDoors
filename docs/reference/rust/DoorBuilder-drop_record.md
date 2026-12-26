# `DoorBuilder::drop_record` (Rust)

Select a saved caller for startup.

## Synopsis

```rust
pub fn drop_record(self, record: DropRecord) -> Self
```

Related type · [`DropRecord`](types.md#droprecord)

## Description

Use the inspected caller instead of searching for a drop file. All other
session overrides still apply. The source file need no longer exist for
the read-only formats. The usual one-initialization rule applies.

## Return value

The updated builder.

## Errors

Startup errors are reported at initialization.

## Example

```rust
let record = DropRecord::inspect("BBSDEV.DRP", None)?;
let door = Door::builder().drop_record(record).init()?;
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller), [DropRecord::inspect](DropRecord-inspect.md)
