# `local_terminal::poll` (C++20)

Read a local key.

## Synopsis

```cpp
std::optional<key> poll();
```

## Description

Poll without waiting. An unfinished key can require additional polls.
Unix recognizes the OpenDoors escape sequences and decodes UTF-8.
Windows reads console key events. No operator hotkeys or session timers run.

## Return value

A key when available. An empty result or false ready flag indicates no complete key.

## Errors

Throws `error` if the console read fails.

## Example

```cpp
auto key = t.poll();
```

## See also

[Standalone terminals](../../development/terminal-services.md)
