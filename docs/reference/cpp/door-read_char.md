# `door::read_char` (C++20)

Read one printable character or Enter.

## Synopsis

```cpp
std::optional<char32_t> read_char(read_options options = {});
std::optional<char32_t> read_char(read_options options, char_policy policy);
```

## Description

The reader ignores extended keys and reports Enter as CR.

Set `echo`, `newline`, `mask`, `no_edit`, `cancel` and `deadline` in `read_options`. The default is silent with no trailing newline. A mask requires echo. A nonzero cancel code interrupts the read. Deadlines use absolute session time.

Set `char_policy::controls` to also accept controls including Backspace and DEL. NUL and extended keys are skipped. The cancel key takes precedence.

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
