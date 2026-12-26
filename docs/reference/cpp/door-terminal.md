# `door::terminal` (C++20)

Copy the advertised screen dimensions and capabilities.

## Synopsis

```cpp
terminal_info terminal() const;
```

## Description

For full-screen layout use [`door.geometry().fits(width, height)`](door-geometry.md).
The `terminal_info::fits` check uses the configured page length. A DOOR32
caller can have 23 paging rows on a 25-row display. A smaller active
window can still limit drawing. Check ANSI capability before cursor positioning. RIP capability is
independent. The effective encoding includes launcher overrides and governs remote
text input. Display cells remain CP437. Read a new snapshot to observe changed
settings.

## Return value

A `terminal_info` with unsigned `columns` and `rows`, booleans `ansi` and `rip`, and
`charset` of type `encoding`.

## Errors

This reads the session state without probing the peer. An operation that triggers native
shutdown reports `errc::session_ended`.

## Example

`door` is an active `opendoors::door&`.

```cpp
auto t = door.terminal();
if (t.ansi && t.columns >= 40) door.set_cursor(0, 39);
```

## See also

[`door::connection`](door-connection.md),
[`door::set_cursor`](door-set_cursor.md),
[`door::read_line`](door-read_line.md),
[C++ exceptions](index.md#errors)
