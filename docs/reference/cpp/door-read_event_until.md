# `door::read_event_until` (C++20)

Wait for one decoded key until an absolute session deadline.

## Synopsis

```cpp
std::optional<event> read_event_until(std::chrono::milliseconds deadline);
```

## Description

Compute the deadline with `elapsed`. An expired deadline still permits available
input. The decoder retains an incomplete multibyte character across a timeout.
Resume with a decoded read or deliberately clear pending input.

## Return value

An `event` with `value` (`char32_t` or `extended_key`) and `source` (`origin::local`
or `origin::remote`), or `std::nullopt` on timeout.

## Errors

A negative deadline or one whose seconds exceed the native [`DWORD`](../types.md#dword) range reports
`errc::invalid_argument`. Strict decoding errors report `errc::encoding`. Loss of
carrier can report `errc::disconnected`.

## Example

Use `opendoors` names and `std::chrono_literals` with an active `door& d`.

```cpp
auto end = d.elapsed() + 5s;
if (auto e = d.read_event_until(end))
    if (std::holds_alternative<extended_key>(e->value))
        d.println("Function or navigation key");
```

## See also

[`door::elapsed`](door-elapsed.md),
[`door::read_event_for`](door-read_event_for.md),
[`door::read_byte_event_until`](door-read_byte_event_until.md),
[`door::clear_input`](door-clear_input.md),
[`od_get_input_until`](../api/od_get_input_until.md),
[C++ exceptions](index.md#errors)
