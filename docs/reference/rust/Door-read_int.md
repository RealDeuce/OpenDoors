# `Door::read_int` (Rust)

Read a bounded signed 32-bit integer.

## Synopsis

```rust
pub fn read_int(&mut self, range: std::ops::RangeInclusive<i32>, default: Option<i32>,
    invalid: Option<&str>, options: ReadOptions) -> Result<Option<i32>>
```

Related type · [`ReadOptions`](types.md#readoptions)

## Description

Accept an optional sign and decimal digits within the inclusive bounds.
The line holds at most 11 characters including the sign. Leading zeroes
are decimal. Empty input selects a supplied default. The reader rejects
an entire out-of-range, nonnumeric or overlong line. For example, `0200`
cannot supply 20 to a prompt accepting 5 through 20.

By default an invalid response returns immediately. Supply an invalid-input
message to print it literally and retry. An empty message retries silently.
All attempts share the same absolute deadline. Echo and trailing newline
are independent and both default to off.

Pass `None` to omit the default or the retry message.

Use `ReadOptions::invalid_attribute` for a temporary PC attribute on the retry message.
Omit it to inherit the current color. Plain terminals receive literal text.

## Return value

Returns `Some` with the value or `None` on cancellation.

## Errors

Invalid input reports `Error::InvalidInput` and expiry reports `Error::Timeout`.

## Example

```rust
let price = door.read_int(5..=20, Some(11), Some("Enter 5 to 20. "), ReadOptions::default())?;
```

## See also

[`od_read_integer()`](../api/od_read_integer.md)
