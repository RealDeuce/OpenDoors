# `Door::pause` (Rust)

Pause for any key or wait specifically for Enter.

## Synopsis

```rust
pub fn pause(&mut self, message: &str, options: PauseOptions) -> Result<char>
```

Related type · [`PauseOptions`](types.md#pauseoptions)

## Description

Pass an empty message for the built-in prompt. By default any key resumes
and the prompt ends with CRLF. Extended keys return zero. Set `enter_only`
to require Enter. Only `PauseOptions.inline` controls the trailing CRLF.
Set it to `true` to stay on the same line. The nested `read.newline` setting
has no effect on a pause. An optional PC attribute
temporarily colors the prompt. Plain terminals ignore it. Use `read.deadline`
for an absolute timeout on the session clock.

## Return value

Returns the key as a Unicode character. Enter returns CR. Extended keys return NUL.
Inspect the result to implement special actions such as nonstop or abort.

## Errors

Expiry reports `Error::Timeout`. Invalid parameters and session failures are errors.

## Example

```rust
let key = d.pause("Continue?", opendoors::PauseOptions { inline: true, attribute: Some(14), ..Default::default() })?;
```

## See also

[Selection](Door-select.md)
