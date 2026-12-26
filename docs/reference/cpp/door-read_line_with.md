# `door::read_line_with` (C++20)

Read a Unicode line with configurable editing and echo.

## Synopsis

```cpp
std::optional<std::string> read_line_with(std::size_t capacity, read_options options = {});
std::optional<std::string> read_line_with(std::size_t capacity, read_options options, line_policy policy);
```

## Description

Capacity is 1 through 65534 UTF-8 bytes. By default, overflow rejects the entire line.

Set `echo`, `newline`, `mask`, `no_edit`, `cancel` and `deadline` in `read_options`. The default is silent with no trailing newline. A valid mask is ignored when echo is off. Set the cancel character using a char32_t value. Zero disables cancellation. Cancelling on CR consumes a paired LF on the next translated read from that source. Deadlines use absolute session time.

Set `line_policy::discard` to ignore excess and unrepresentable input. Backspace edits the last accepted character. Integer prompts remain strict.

## Return value

Returns the response or `std::nullopt` on cancellation.

## Errors

Expiration throws `error` with `errc::timeout`. Invalid input reports `errc::invalid_input`.

## Example

```cpp
auto secret = d.read_line_with(32);
```

## See also

[`od_read_prompt()`](../api/od_read_prompt.md)
