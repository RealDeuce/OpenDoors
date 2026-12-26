# `door::supports_color` (C++20)

Check whether the session supports temporary colors.

## Synopsis

```cpp
bool supports_color() const;
```

## Description

Reads the current ANSI and AVATAR flags without sending a terminal probe.
DOORDROP monochrome mode disables color.

## Return value

True when the operation is available.

## Errors

Use during an active session. The usual session ownership and lifetime checks apply.

## Example

```cpp
if (d.supports_color()) d.set_attribute(14);
```

## See also

[`print_literal`](door-print_literal.md)
