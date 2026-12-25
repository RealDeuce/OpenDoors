# `Door::set_silent` (Rust)

Change silent mode for the active session.

## Synopsis

```rust
pub fn set_silent(&mut self, silent: bool) -> Result<()>
```

## Description

Enable silent mode to suppress subsequent local presentation and operator
commands that honor the flag. Caller communication continues. Clearing the
flag does not create a display omitted at startup or repeat the name prompt.

## Return value

Returns `Ok(())` on success.

## Errors

Returns `Error::SessionEnded` after shutdown.

## Example

```rust
door.set_silent(true)?;
```

## See also

[`Door::poll`](Door-poll.md), [`od_set_silent()`](../api/od_set_silent.md)
