# `User::name_bytes` (Rust)

Read the exact caller-name bytes used by legacy records.

## Synopsis

```rust
pub fn name_bytes(&self) -> &[u8]
```

Related type · [`User`](types.md#user)

## Description

These bytes represent the current user field before decoding for display.
They include startup normalization and later edits. Use the inspected
record for the original encoded spelling. Keep using the current field
when matching a [Vote record](../../guides/examples.md#vote) saved that way.

## Return value

A byte slice borrowed from the `User` snapshot.

## Errors

This is an infallible snapshot accessor. It does not refresh the caller.

## Example

Read a snapshot using `door`.

```rust
let u = door.user()?;
let name = u.name_bytes().to_vec();
door.println(format_args!("Record key length: {}", name.len()))?;
```

## See also

[`Door::user`](Door-user.md),
[`UserId::as_bytes`](UserId-as_bytes.md),
[Rust errors](index.md#errors)
