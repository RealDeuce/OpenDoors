# `DropRecord::handle` (Rust)

Read an inherited handle or socket number, including zero.

## Synopsis

```rust
pub fn handle(&self) -> Option<usize>
```

Related type · [`DropRecord`](types.md#droprecord)

## Description

Read an inherited handle or socket number, including zero. A local placeholder, COM port or stdio stream has no inherited handle. This does not probe or adopt the descriptor.

## Return value

`Option<usize>`.

## Errors

No I/O. The original field text remains available.

## Example

```rust
let value = record.handle();
```

## See also

[Saved drop-file fields](DropRecord-source.md)
