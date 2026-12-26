# `od_terminal_poll()`

Read a local key.

## Synopsis

```c
INT od_terminal_poll(tODTerminal *terminal, DWORD *key, BOOL *extended);
```

## Description

Poll without waiting. An unfinished key can require additional polls.
Unix decodes UTF-8 and recognizes SS3 End (`ESC O F`). Ctrl-H
returns Backspace. DEL (`0x7F`) returns Backspace when the original
terminal erase setting (`VERASE`) is DEL. Otherwise it returns extended
Delete. Forward Delete (`ESC [ 3 ~`) always returns extended Delete.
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
