# `door::user` (C++20)

Copy the active caller’s identity and profile.

## Synopsis

```cpp
user_info user() const;
```

## Description

Use `user_info::display_name()` for the alias or, if empty, the name.
[Fit the label](fit_text.md) before showing it in a fixed-width field.

Use `name`, `alias` and `location` for UTF-8 text and `security` for the unsigned
access level. `name_bytes` returns the current encoded name after case conversion and edits.
Inspect the drop file for the original spelling.
BBSDEV fields use UTF-8 independently of the wire encoding. Other legacy fields use
CP437.

For new persistent data use [source identity](door-launch_info.md).
The opaque session ID preserves existing save keys. A legacy key can depend
on the formatted name and a 16-bit number. Two DOOR32 users named Ada with
accounts 42 and 65578 can share that key. Migrate existing saves deliberately.

## Return value

An owned `user_info`. `id` is an optional byte string. The snapshot survives later
calls and shutdown.

## Errors

Malformed UTF-8 in a BBSDEV field reports `errc::encoding` under strict conversion.
Replacement mode substitutes U+FFFD.

## Example

`door` is an active `opendoors::door&`.

```cpp
auto u = door.user();
door.println(u.id ? "Ranked play" : "Guest play");
```

## See also

[`door::system`](door-system.md),
[`door::terminal`](door-terminal.md),
[`od_get_user_id`](../api/od_get_user_id.md),
[C++ exceptions](index.md#errors)
