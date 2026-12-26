# `Door::pause` (Rust)

Pause for any key or wait specifically for Enter.

## Synopsis

```rust
pub fn pause(&mut self, message: &str, enter_only: bool, options: ReadOptions) -> Result<char>
```

Related type · [`ReadOptions`](types.md#readoptions)

## Description

Print the literal message, wait and finish with CRLF. Pass an empty message to
use the built-in prompt. Enter-only mode uses the configured press-key
message by default. A CR, LF or CRLF counts as one Enter.

Only the absolute session deadline and pending CRLF state apply from
the read options. Input is silent. The kernel continues servicing the session.

See [pause_with](Door-pause_with.md) for inline and colored prompts.

## Return value

Returns the key as a Unicode character. Enter returns CR. Extended keys return NUL.
Inspect the result to implement special actions such as nonstop or abort.

## Errors

Expiry reports `Error::Timeout`. Invalid parameters and session failures are errors.

## Example

```rust
let key = d.pause("Continue?", false, ReadOptions::default())?;
```

## See also

[Selection](Door-select.md)
