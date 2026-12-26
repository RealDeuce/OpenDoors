# `od_get_launch_info_ex()`

Read the active launch classification and original account fields.

## Synopsis

```c
INT od_get_launch_info_ex(BOOL *local, const char **id, const char **number, BOOL *has_source_key);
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

The `has_source_key` flag reports whether the launcher supplied a
nonempty key, even when the key and number have identical text. A
DOORDROP file with only USER_NUMBER=42 yields the ID "42" and a
clear key flag. If neither field exists, both strings are empty and the
flag is clear. Treat an empty ID as unidentified.

All outputs are optional. Copy borrowed strings before shutdown.

## Return value

The format code. Optional outputs receive the local flag, original ID, number and key flag.

## Errors

Returns -1 outside an active session or during a prohibited callback.

## Example

```c
BOOL local, keyed;
const char *id, *number;
INT format = od_get_launch_info_ex(&local, &id, &number, &keyed);
```

## See also

[Basic query](od_get_launch_info.md), [Legacy user ID](../api/od_get_user_id.md), [Inspected records](../../guides/launcher-options.md#inspecting-a-caller)
