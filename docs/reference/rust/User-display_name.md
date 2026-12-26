# `User::display_name` (Rust)

Choose a caller label.

## Synopsis

```rust
pub fn display_name(&self) -> &str
```

Related type · [`User`](types.md#user)

## Description

Prefer a nonempty alias and fall back to the caller's name. This is
a display label. Use [source identity](Door-launch_info.md) for new persistent records.
Fit the label before displaying it in a fixed-width field.

## Return value

The alias or name.

## Errors

No session access or error result.

## Example

```rust
let name = user.display_name();
```

## See also

[Caller snapshot](Door-user.md)
