# `od_get_launch_info()`

Read the active launch classification and original account fields.

## Synopsis

```c
INT od_get_launch_info(BOOL *local, const char **id, const char **number);
```

## Description

The format identifies the drop file. Locality includes explicit local
classification. The original ID is the launcher's key or the account
number when no key was supplied. The number retains its spelling before
projection to the historical 16-bit field. An absent field is empty,
distinct from `"0"`. Names and caller edits do not change these values.

Keep existing save keys until you plan a migration. For example, DOOR32
accounts 42 and 65578 with the same name can share a legacy key. Include
the BBS and format in a new account namespace when appropriate.

For a new door, distinguish an explicit launcher key from an account
fallback. When requesting both strings, `id != number` (pointer comparison)
indicates a separate key even if the two strings have identical contents.
An empty fallback provides no account identity.

All outputs are optional. Copy borrowed strings before shutdown.

## Return value

The format code. Optional outputs receive the local flag, original ID and number.

## Errors

Returns -1 outside an active session or during a prohibited callback.

## Example

```c
BOOL local;
const char *id, *number;
INT format = od_get_launch_info(&local, &id, &number);
```

## See also

[Legacy user ID](../api/od_get_user_id.md), [Inspected records](../../guides/launcher-options.md#inspecting-a-caller)
