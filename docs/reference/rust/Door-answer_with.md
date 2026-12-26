# `Door::answer_with` (Rust)

Choose a printable ASCII answer with an optional default.

## Synopsis

```rust
pub fn answer_with(&mut self, choices: &str, default: Option<char>, options: ReadOptions) -> Result<Option<char>>
```

Related type · [`ReadOptions`](types.md#readoptions)

## Description

Matching ignores ASCII case and returns the spelling in the supplied choices. The default must be a listed choice.

Configure `ReadOptions` starting from `ReadOptions::default()`. The default is silent with no trailing newline. A valid mask is ignored when echo is off. A nonzero cancel code interrupts the read. Deadlines use absolute session time.

## Return value

Returns `Some` with the response or `None` on cancellation.

## Errors

An expired deadline returns `Error::Timeout`. Invalid input returns `Error::InvalidInput`.

## Example

```rust
let choice = door.answer_with("PQ", Some('P'), ReadOptions::default())?;
```

## See also

[`od_read_prompt()`](../api/od_read_prompt.md)
