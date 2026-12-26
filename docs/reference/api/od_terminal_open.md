# `od_terminal_open()`

Acquire a local editor console.

## Synopsis

```c
tODTerminal *od_terminal_open(void);
```

## Description

Use one owner before the first door session. Unix requires a controlling
terminal with VT alternate screen support and UTF-8 input. Windows uses a
private console buffer. Standard streams remain available for other uses.
Close before starting the door. The session initialization attempt is
still available after a successful close.

## Return value

An opaque pointer or NULL. Pass it to [od_terminal_close](od_terminal_close.md) exactly once.

## Errors

Returns NULL if busy, unavailable or on DOS.

## Example

```c
tODTerminal *t = od_terminal_open();
if (t) od_terminal_close(t);
```

## See also

[Standalone terminals](../../development/terminal-services.md)
