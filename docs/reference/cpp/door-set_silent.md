# `door::set_silent` (C++20)

Change silent mode for the active session.

## Synopsis

```cpp
void set_silent(bool silent);
```

## Description

Enable silent mode to suppress subsequent local presentation and operator
commands that honor the flag. Caller communication continues. Clearing the
flag does not create a display omitted at startup or repeat the name prompt.

## Return value

Returns `void`.

## Errors

Throws `opendoors::error` if the session has ended.

## Example

```cpp
d.set_silent(true);
```

## See also

[`door::poll`](door-poll.md), [`od_set_silent()`](../api/od_set_silent.md)
