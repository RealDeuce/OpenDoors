# `Door::user` (Rust)

Copy the active caller’s identity and profile.

## Synopsis

```rust
pub fn user(&mut self) -> Result<User>
```

## Description

Use `name`, `alias` and `location` for owned strings and `security` for the `u16`
access level. `name_bytes()` preserves the original field for legacy record matching.
BBSDEV fields use UTF-8 independently of the wire encoding. Other legacy fields use
CP437.

Prefer the opaque ID for persistent records. BBSDEV provides the exact key. Legacy
keys can depend on a reused user number or name. Never normalize, split or display an
ID as if it were a caller name.

## Return value

`Ok(User)` with `id: Option<UserId>`. The snapshot survives later calls and shutdown.

## Errors

Malformed UTF-8 in a BBSDEV field reports `Error::Encoding` under strict conversion.
Replacement mode substitutes U+FFFD. Borrow the active door on the opening thread. It
cannot cross threads.

## Example

`door` is a `&mut Door` in a function returning `opendoors::Result<()>`.

```rust
let u = door.user()?;
door.println(if u.id.is_some() { "Ranked play" } else { "Guest play" })?;
```

## See also

[`Door::system`](Door-system.md),
[`Door::terminal`](Door-terminal.md),
[`UserId::as_bytes`](UserId-as_bytes.md),
[`User::name_bytes`](User-name_bytes.md),
[`od_get_user_id`](../api/od_get_user_id.md),
[Rust errors](index.md#errors)
