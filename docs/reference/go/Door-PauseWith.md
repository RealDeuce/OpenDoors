# `Door.PauseWith` (Go)

Wait for a key with an optional color and trailing newline.

## Synopsis

```go
func (d *Door) PauseWith(message string, enterOnly bool, o ReadOptions,
    newline bool, attribute *byte) (rune, error)
```

## Description

Use the normal pause key and deadline rules. Set `newline` to false to
omit the final CRLF. Supply a PC attribute to temporarily color just the
prompt. The previous color is restored before waiting. The plain fallback
displays the same literal prompt.

## Return value

The accepted character. Extended keys return NUL and Enter returns CR.

## Errors

An expired deadline, unencodable prompt or ended session can fail the operation.

## Example

```go
gold := byte(14)
key, err := d.PauseWith("Continue?", false, od.ReadOptions{}, false, &gold)
```

## See also

[Pause](Door-Pause.md)
