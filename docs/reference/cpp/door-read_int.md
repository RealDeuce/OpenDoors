# `door::read_int` (C++20)

Read a bounded signed 32-bit integer.

## Synopsis

```cpp
std::optional<std::int32_t> read_int(std::int32_t minimum, std::int32_t maximum,
    std::optional<std::int32_t> fallback = {}, std::optional<std::string_view> invalid = {},
    read_options options = {}, std::optional<unsigned char> invalid_attribute = {});
```

## Description

Accept an optional sign and decimal digits within the inclusive bounds.
The line holds at most 11 characters including the sign. Leading zeroes
are decimal. Empty input selects a supplied default. The reader rejects
an entire out-of-range, nonnumeric or overlong line. For example, `0200`
cannot supply 20 to a prompt accepting 5 through 20.

By default an invalid response returns immediately. Supply an invalid-input
message to print it literally and retry. An empty message retries silently.
All attempts share the same absolute deadline. Echo and trailing newline
are independent and both default to off.

Pass `std::nullopt` to omit the fallback or the retry message.

Use `invalid_attribute` for a temporary PC attribute on the retry message.
Omit it to inherit the current color. Plain terminals receive literal text.

## Return value

Returns the integer or `std::nullopt` on cancellation.

## Errors

An invalid response throws `errc::invalid_input` through `error`. Expiration reports `errc::timeout`.

## Example

```cpp
auto price = d.read_int(5, 20, 11, "Enter 5 to 20. ");
```

## See also

[`od_read_integer()`](../api/od_read_integer.md)
