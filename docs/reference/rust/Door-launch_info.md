# `Door::launch_info` (Rust)

Read the active launch classification and original account fields.

## Synopsis

```rust
pub fn launch_info(&mut self) -> Result<LaunchInfo>
```

Related type · [`LaunchInfo`](types.md#launchinfo)

## Description

The format identifies the drop file. Locality includes explicit local
classification. The original ID is the launcher's key or the account
number when no key was supplied. The number retains its spelling before
projection to the historical 16-bit field. An absent field is empty,
distinct from `"0"`. Names and caller edits do not change these values.

Keep existing save keys until you plan a migration. For example, DOOR32
accounts 42 and 65578 with the same name can share a legacy key. Include
the BBS and format in a new account namespace when appropriate.

## Return value

A snapshot with `format`, `local`, `source_id`, `source_number` and `has_source_key`.
The flag distinguishes a launcher key from an account-number fallback.

## Errors

Requires an active session on the owning thread.

## Example

```rust
let original = door.launch_info()?;
```

## See also

[Legacy user ID](../api/od_get_user_id.md), [Inspected records](../../guides/launcher-options.md#inspecting-a-caller)
