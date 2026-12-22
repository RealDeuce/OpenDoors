# `door::read_byte_event` (C++20)

Read an input event without decoding text characters.

## Synopsis

```cpp
std::optional<byte_event> read_byte_event(std::optional<duration> timeout = {},
                                          input_mode mode = input_mode::translated);
```

## Description

Omit the timeout to block or pass zero to poll. Finite waits round up to whole
milliseconds and must fall between zero and 4,294,967,294 ms.

`input_mode::translated` recognizes terminal sequences and control-key alternatives.
`raw_controls` translates sequences but leaves control bytes intact. `raw` delivers
remote bytes individually, including NUL.

## Return value

An optional `byte_event` containing `unsigned char byte`, `bool extended` and
`origin source`. An extended event carries a key code. A timeout returns
`std::nullopt`.

## Errors

Invalid timeout values report `errc::invalid_argument`. Carrier loss can report
`errc::disconnected`. Finish a partial decoded key or deliberately discard it with
[`clear_input`](door-clear_input.md) first. Pending decoded input reports
`errc::unsupported`.

## Example

Use `opendoors` names and `std::chrono_literals` with an active `door& d`.

```cpp
auto e = d.read_byte_event(50ms, input_mode::raw);
if (e && !e->extended && e->byte == 0)
    d.println("Received NUL");
```

## See also

[`door::read_byte_event_until`](door-read_byte_event_until.md),
[`door::read_event_for`](door-read_event_for.md),
[`door::key_byte`](door-key_byte.md),
[`od_get_input`](../api/od_get_input.md),
[C++ exceptions](index.md#errors)
