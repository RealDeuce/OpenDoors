# `Door::pause_with` (Rust)

Wait for a key with an optional color and trailing newline.

## Synopsis

```rust
pub fn pause_with(&mut self, message: &str, enter_only: bool,
    options: ReadOptions, newline: bool, attribute: Option<u8>) -> Result<char>
```

Related type · [`ReadOptions`](types.md#readoptions)

## Description

Use the normal pause key and deadline rules. Set `newline` to false to
omit the final CRLF. Supply a PC attribute to temporarily color just the
prompt. The previous color is restored before waiting. The plain fallback
displays the same literal prompt.

## Return value

The accepted character. Extended keys return NUL and Enter returns CR.

## Errors

An expired deadline, unencodable prompt or ended session can fail the operation.

## Example

```rust
let key = d.pause_with("Continue?", false, Default::default(), false, Some(14))?;
```

## See also

[Pause](Door-pause.md)
