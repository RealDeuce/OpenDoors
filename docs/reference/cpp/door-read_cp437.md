# `door::read_cp437` (C++20)

Read a line of CP437 bytes.

## Synopsis

```cpp
std::optional<std::string> read_cp437(std::size_t capacity, read_options options = {});
std::optional<std::string> read_cp437(std::size_t capacity, read_options options, line_policy policy);
```

## Description

Capacity is 1 through 65534 CP437 bytes. By default, overflow or an unmappable character rejects the entire line.

Set `echo`, `newline`, `mask`, `no_edit`, `cancel` and `deadline` in `read_options`. The default is silent with no trailing newline. A valid mask is ignored when echo is off. A nonzero cancel code interrupts the read. Deadlines use absolute session time.

Set `line_policy::discard` to ignore excess and unrepresentable input. Backspace edits the last accepted character. Integer prompts remain strict.

## Return value

Returns the response or `std::nullopt` on cancellation.

## Errors

Expiration throws `error` with `errc::timeout`. Invalid input reports `errc::invalid_input`.

## Example

```cpp
auto bytes = d.read_cp437(18);
```

## See also

[`od_read_prompt()`](../api/od_read_prompt.md)
