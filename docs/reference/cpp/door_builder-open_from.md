# `door_builder::open_from` (C++20)

Start from an inspected caller.

## Synopsis

```cpp
door open_from(const drop_record& caller) const;
```

## Description

Use the inspected caller instead of searching for a drop file. All other
session overrides still apply. The source file need no longer exist for
the read-only formats. The usual one-initialization rule applies.

## Return value

A live door.

## Errors

Inspection validates the primary. When enabled, [Wildcat companion checks](../api/od_check_wildcat.md)
run before claiming the session. Catch `drop_error` and check `kind()`, `path()`
and `system_error()`. Native startup checks again and can terminate the
process if files change after the check.

Normal startup errors apply. A moved-from record gives errc::invalid_argument.

## Example

```cpp
auto caller = opendoors::drop_record::detect("BBSDEV.DRP");
auto d = opendoors::door::builder().open_from(caller);
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller), [drop_record](drop_record.md)
