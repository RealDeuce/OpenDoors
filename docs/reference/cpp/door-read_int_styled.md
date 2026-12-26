# `door::read_int_styled` (C++20)

Read a bounded signed 32-bit integer.

## Synopsis

```cpp
std::optional<std::int32_t> read_int_styled(std::int32_t minimum, std::int32_t maximum,
    std::optional<std::int32_t> fallback, std::optional<std::string_view> invalid,
    int attribute,
    read_options options = {});
```

## Description

The PC attribute applies only to the literal retry text. The previous
attribute is restored before input resumes. Plain terminals receive the
same text without color. Use -1 to inherit the current attribute, or 0 through 255.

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

## Return value

Returns the integer or `std::nullopt` on cancellation.

## Errors

An invalid response throws `errc::invalid_input` through `error`. Expiration reports `errc::timeout`.

## Example

```cpp
auto price = d.read_int_styled(5, 20, 11, "Enter 5 to 20. ", 14);
```

## See also

[`od_read_integer_styled()`](../api/od_read_integer_styled.md)
