# `door::read_char` (C++20)

Read one printable character or Enter.

## Synopsis

```cpp
std::optional<char32_t> read_char(read_options options = {});
std::optional<char32_t> read_char(read_options options, char_policy policy);
```

## Description

The reader ignores extended keys and reports Enter as CR.

Set `echo`, `newline`, `mask`, `no_edit`, `cancel` and `deadline` in `read_options`. The default is silent with no trailing newline. A valid mask is ignored when echo is off. A nonzero cancel code interrupts the read. Deadlines use absolute session time.

Set `char_policy::controls` to accept Backspace and Ctrl-letter
characters. Remote DEL (`0x7F`) decodes to the extended Delete key and
is skipped, like Up. NUL is skipped. The cancel key takes precedence
for character events.

Use `char_policy::cp437` or `char_policy::cp437_controls` to skip characters outside CP437 before echo or masking.
Skipped input leaves the absolute deadline unchanged. The filter
operates independently of control-key acceptance. It leaves line,
choice and numeric validation unchanged.

## Return value

Returns the response or `std::nullopt` on cancellation.

## Errors

Expiration throws `error` with `errc::timeout`. Invalid input reports `errc::invalid_input`.

## Example

```cpp
auto key = d.read_char();
```

## See also

[`od_read_prompt()`](../api/od_read_prompt.md)
