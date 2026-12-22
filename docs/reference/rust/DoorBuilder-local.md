# `DoorBuilder::local` (Rust)

Force a local session and ignore launcher records.

## Synopsis

```rust
pub fn local(mut self) -> Self
```

## Description

This clears a previously selected drop path. Native startup skips drop-file discovery,
including `BBSDEV_DRP`. A subsequent drop-file option selects launcher mode again.
Local callers share the same reservation identity even if given different node
numbers. Use silent mode separately to suppress the name prompt.

## Return value

The updated `DoorBuilder`. This consumes the previous value.

## Errors

The setting itself succeeds. Remote-only transfers in a local session report
`Error::Unsupported`.

## Example

```rust
let cfg = Door::builder().local().silent();
```

## See also

[`DoorBuilder::drop_file`](DoorBuilder-drop_file.md),
[`DoorBuilder::silent`](DoorBuilder-silent.md),
[`Door::connection`](Door-connection.md),
[`DoorBuilder::init`](DoorBuilder-init.md),
[Rust errors](index.md#errors)
