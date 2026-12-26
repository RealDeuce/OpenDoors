# `od_terminal_close()`

Release the local console.

## Synopsis

```c
BOOL od_terminal_close(tODTerminal *terminal);
```

## Description

Restore the saved input mode and original display and release all owned
handles. Even if a restoration step fails the handle can no longer be used.
Explicit close lets the caller detect the failure.

## Return value

TRUE indicates successful restoration.

## Errors

FALSE for an invalid handle or a cleanup failure.

## Example

```c
BOOL restored = od_terminal_close(t);
```

## See also

[Standalone terminals](../../development/terminal-services.md)
