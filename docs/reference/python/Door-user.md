# `Door.user` (Python)

Copy the active caller’s identity and profile.

## Synopsis

```python
door.user: User
door.user = value
```

## Description

Use `name`, `alias` and `location` for strings and `security` for the integer access
level. `name_bytes` returns the current encoded name after case conversion and edits.
Inspect the drop file for the original spelling. BBSDEV
fields use UTF-8 independently of the wire encoding. Other legacy fields use CP437.

For new persistent data use [source identity](Door-launch_info.md).
For existing saves, compare the complete legacy `id` bytes. The construction
depends on the host format. For example, a DOOR32 account of 65578 and
a formatted caller name of Ada can yield `b"42:Ada"` because the legacy
number is a 16-bit projection. Blank and zero account numbers can both
yield `b"0:Ada"`. Launcher keys in other formats can be arbitrary bytes,
so splitting the ID at a colon is unreliable. Two DOOR32 users named Ada with
accounts 42 and 65578 can share that key. Migrate existing saves deliberately.

Read the [full caller field list](types.md#user), including download counts,
menu stack and profile. Modify a fresh copy with `dataclasses.replace` and
assign it back. Validation precedes the update. Leave the derived `id` and
`name_bytes` alone. A changed name or number may produce a different ID on
the next read. Keep [password values](resources.md#secret) private.

Field limits count encoded bytes. Passwords allow 15 bytes. Menu depth
is at most 20 for QuickBBS and 50 otherwise. Invalid lengths, changes to
derived fields, embedded NULs or line breaks can raise `ValueError`.
Shutdown writes only fields supported by the [active format](Door-drop_file_info.md).
Some old formats narrow counters to 16 bits. BBSDEV has no rewrite.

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
from dataclasses import replace

caller = door.user
door.println("Guest play" if caller.id is None else "Ranked play")
door.user = replace(caller, screen_length=24)
```

## See also

[`Door.system`](Door-system.md),
[`Door.terminal`](Door-terminal.md),
[`od_get_user_id`](../api/od_get_user_id.md),
[Python exceptions](index.md#ownership-and-errors)
