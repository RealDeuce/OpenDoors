# `door::supports_cursor` (C++20)

Check whether the session supports cursor positioning.

## Synopsis

```cpp
bool supports_cursor() const;
```

## Description

Reads the current ANSI and AVATAR flags without sending a terminal probe.
A monochrome graphics session can still position the cursor.

## Return value

True when the operation is available.

## Errors

Use during an active session. The usual session ownership and lifetime checks apply.

## Example

```cpp
if (d.supports_cursor()) d.set_cursor(0, 0);
```

## See also

[`print_literal`](door-print_literal.md)
