# `local_terminal::size` (C++20)

Measure the local editor.

## Synopsis

```cpp
std::pair<unsigned, unsigned> size() const;
```

## Description

Measure the active editor viewport. Resize can change these values between calls.

## Return value

Columns and rows in that order.

## Errors

Throws `error` if measurement fails.

## Example

```cpp
auto [columns, rows] = t.size();
```

## See also

[Standalone terminals](../../development/terminal-services.md)
