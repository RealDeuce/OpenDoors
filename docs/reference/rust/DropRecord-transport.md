# `DropRecord::transport` (Rust)

Identify the declared connection method before overrides.

## Synopsis

```rust
pub fn transport(&self) -> DropTransport
```

Related types · [`DropRecord`](types.md#droprecord) · [`DropTransport`](types.md#droptransport)

## Description

Identify the declared connection method before overrides. Unknown or missing tokens give the unknown variant.

## Return value

`DropTransport`.

## Errors

No I/O. The original field text remains available.

## Example

```rust
let value = record.transport();
```

## See also

[Saved drop-file fields](DropRecord-source.md)
