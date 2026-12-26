# `LocalTerminal.Poll` (Go)

Read a local key.

## Synopsis

```go
func (t *LocalTerminal) Poll() (Key, bool, error)
```

## Description

Poll without waiting. An unfinished key can require additional polls.
Unix recognizes the OpenDoors escape sequences and decodes UTF-8.
Windows reads console key events. No operator hotkeys or session timers run.

## Return value

A key when available. An empty result or false ready flag indicates no complete key.

## Errors

Returns an error if the console read fails.

## Example

```go
key, ready, err := t.Poll()
```

## See also

[Standalone terminals](../../development/terminal-services.md)
