# `LocalTerminal.Close` (Go)

Release the local console.

## Synopsis

```go
func (t *LocalTerminal) Close() error
```

## Description

Restore the saved input mode and original display and release all owned
handles. Even if a restoration step fails the handle can no longer be used.
Explicit close lets the caller detect the failure.

## Return value

No data on success.

## Errors

Returns an error if restoration fails.

## Example

```go
if err := t.Close(); err != nil { return err }
```

## See also

[Standalone terminals](../../development/terminal-services.md)
