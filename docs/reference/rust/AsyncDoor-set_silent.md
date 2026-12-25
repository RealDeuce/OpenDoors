# `AsyncDoor::set_silent` (Rust)

Change silent mode for the active session.

## Synopsis

```rust
pub async fn set_silent(&mut self, silent: bool) -> Result<()>
```

Related type · [`AsyncDoor`](types.md#asyncdoor)

## Description

Enable silent mode to suppress subsequent local presentation and operator
commands that honor the flag. Caller communication continues. Clearing the
flag does not create a display omitted at startup or repeat the name prompt.

## Return value

Returns `Ok(())` on success.

## Errors

Propagates worker errors, including `Error::SessionEnded`.

## Example

```rust
door.set_silent(true).await?;
```

## See also

[`AsyncDoor::poll`](AsyncDoor-poll.md), [`od_set_silent()`](../api/od_set_silent.md)
