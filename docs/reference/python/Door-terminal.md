# `Door.terminal` (Python)

Copy the advertised screen dimensions and capabilities.

## Synopsis

```python
door.terminal: Terminal
```

## Description

The reported dimensions describe the session screen. A smaller active window can still
limit drawing. Check ANSI capability before cursor positioning. RIP capability is
independent. The effective encoding includes launcher overrides and governs remote
text input. Display cells remain CP437. Read a new snapshot to observe changed
settings.

## Return value

A frozen `Terminal(columns, rows, ansi, rip, encoding)` with `Encoding.CP437` or
`Encoding.UTF8`.

## Errors

This reads the session state without probing the peer. Use the thread and process that
entered the context. Reentry, a closed owner or a different thread raises
`OwnershipError`. An operation that triggers native shutdown reports `SessionEnded`.

## Example

`door` is inside its `with` block.

```python
t = door.terminal
if t.ansi and t.columns >= 40:
    door.set_cursor(0, 39)
```

## See also

[`Door.connection`](Door-connection.md),
[`Door.set_cursor`](Door-set_cursor.md),
[`Door.read_line`](Door-read_line.md),
[Python exceptions](index.md#ownership-and-errors)
