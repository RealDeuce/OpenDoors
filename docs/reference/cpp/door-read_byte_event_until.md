# `door::read_byte_event_until` (C++20)

Read a byte or extended key against a fixed session deadline.

## Synopsis

```cpp
std::optional<byte_event> read_byte_event_until(std::chrono::milliseconds deadline,
                                                input_mode mode = input_mode::translated);
```

## Description

Pass an absolute millisecond value from the `elapsed` clock. Reuse it when reading
multiple bytes under one time limit.

`input_mode::translated` recognizes terminal sequences and control-key alternatives.
`raw_controls` translates sequences but leaves control bytes intact. `raw` delivers
remote bytes individually, including NUL.

## Return value

An optional `byte_event` containing `unsigned char byte`, `bool extended` and
`origin source`. An extended event carries a key code. A timeout returns
`std::nullopt`.

## Errors

A negative deadline or one whose seconds exceed the native [`DWORD`](../types.md#dword) range reports
`errc::invalid_argument`. Carrier loss can report `errc::disconnected`. Finish a
partial decoded key or deliberately discard it with
[`clear_input`](door-clear_input.md) first. Pending decoded input reports
`errc::unsupported`.

## Example

Use `opendoors` names and `std::chrono_literals` with an active `door& d`.

```cpp
auto end = d.elapsed() + 2s;
while (auto e = d.read_byte_event_until(end, input_mode::raw))
    if (!e->extended && e->byte == 13) break;
```

## See also

[`door::elapsed`](door-elapsed.md),
[`door::read_byte_event`](door-read_byte_event.md),
[`door::read_event_until`](door-read_event_until.md),
[`od_get_input_until`](../api/od_get_input_until.md),
[C++ exceptions](index.md#errors)
