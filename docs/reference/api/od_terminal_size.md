# `od_terminal_size()`

Measure the local editor.

## Synopsis

```c
BOOL od_terminal_size(tODTerminal *terminal, WORD *columns, WORD *rows);
```

## Description

Measure the active editor viewport. Resize can change these values between calls.

## Return value

TRUE supplies columns and rows.

## Errors

FALSE on invalid arguments or an OS failure.

## Example

```c
WORD columns, rows;
BOOL measured = od_terminal_size(t, &columns, &rows);
```

## See also

[Standalone terminals](../../development/terminal-services.md)
