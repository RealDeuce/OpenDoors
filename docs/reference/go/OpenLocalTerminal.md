# `OpenLocalTerminal` (Go)

Acquire a local editor console.

## Synopsis

```go
func OpenLocalTerminal() (*LocalTerminal, error)
```

## Description

Use one owner before the first door session. Unix requires a controlling
terminal with VT alternate screen support and UTF-8 input. Windows uses a
private console buffer. Standard streams remain available for other uses.
Close before starting the door. The session initialization attempt is
still available after a successful close.

## Return value

An exclusive terminal owner.

## Errors

Returns an error if busy or unavailable.

## Example

```go
t, err := od.OpenLocalTerminal()
if err != nil { return err }
defer t.Close()
```

## See also

[Standalone terminals](../../development/terminal-services.md)
