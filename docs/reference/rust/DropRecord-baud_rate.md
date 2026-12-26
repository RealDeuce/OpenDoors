# `DropRecord::baud_rate` (Rust)

Read the numeric baud field before session normalization.

## Synopsis

```rust
pub fn baud_rate(&self) -> Option<u32>
```

Related type · [`DropRecord`](types.md#droprecord)

## Description

Read the numeric baud field before session normalization. Zero is a valid reported rate. Nonnumeric or absent fields have no value.

## Return value

`Option<u32>`.

## Errors

No I/O. The original field text remains available.

## Example

```rust
let value = record.baud_rate();
```

## See also

[Saved drop-file fields](DropRecord-source.md)
