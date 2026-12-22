# `Door.user` (Python)

Copy the active caller’s identity and profile.

## Synopsis

```python
door.user: User
```

## Description

Use `name`, `alias` and `location` for strings and `security` for the integer access
level. `name_bytes` preserves the original field for legacy record matching. BBSDEV
fields use UTF-8 independently of the wire encoding. Other legacy fields use CP437.

Prefer the opaque ID for persistent records. BBSDEV provides the exact key. Legacy
keys can depend on a reused user number or name. Never normalize, split or display an
ID as if it were a caller name.

## Return value

A frozen `User`. `id` is `bytes` or `None`. The snapshot survives later calls and
shutdown.

## Errors

Malformed UTF-8 in a BBSDEV field reports `UnicodeError` under strict conversion.
Replacement mode substitutes U+FFFD. Use the thread and process that entered the
context. Reentry, a closed owner or a different thread raises `OwnershipError`.

## Example

`door` is inside its `with` block.

```python
caller = door.user
door.println("Guest play" if caller.id is None else "Ranked play")
```

## See also

[`Door.system`](Door-system.md),
[`Door.terminal`](Door-terminal.md),
[`od_get_user_id`](../api/od_get_user_id.md),
[Python exceptions](index.md#ownership-and-errors)
