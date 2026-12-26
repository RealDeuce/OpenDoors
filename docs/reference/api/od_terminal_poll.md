# `od_terminal_poll()`

Read a local key.

## Synopsis

```c
INT od_terminal_poll(tODTerminal *terminal, DWORD *key, BOOL *extended);
```

## Description

Poll without waiting. An unfinished key can require additional polls.
Unix recognizes the OpenDoors escape sequences and decodes UTF-8.
Windows reads console key events. No operator hotkeys or session timers run.

## Return value

One supplies a Unicode scalar or, if `extended` is true, a scan code. Zero indicates no complete key. Read outputs only on success.

## Errors

Returns -1 on invalid arguments or an input error.

## Example

```c
DWORD key;
BOOL extended;
int ready = od_terminal_poll(t, &key, &extended);
```

## See also

[Standalone terminals](../../development/terminal-services.md)
