# `door::answer_with` (C++20)

Choose a printable ASCII answer with an optional default.

## Synopsis

```cpp
std::optional<char> answer_with(std::string_view choices, std::optional<char> fallback = {}, read_options options = {});
```

## Description

Matching ignores ASCII case and returns the spelling in the supplied choices. The default must be a listed choice.

Set `echo`, `newline`, `mask`, `no_edit`, `cancel` and `deadline` in `read_options`. The default is silent with no trailing newline. A valid mask is ignored when echo is off. A nonzero cancel code interrupts the read. Deadlines use absolute session time.

## Return value

Returns the response or `std::nullopt` on cancellation.

## Errors

Expiration throws `error` with `errc::timeout`. Invalid input reports `errc::invalid_input`.

## Example

```cpp
auto choice = d.answer_with("PQ", 'P');
```

## See also

[`od_read_prompt()`](../api/od_read_prompt.md)
