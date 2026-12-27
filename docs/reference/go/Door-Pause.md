# `Door.Pause` (Go)

Pause for any key or wait specifically for Enter.

## Synopsis

```go
func (d *Door) Pause(message string, o PauseOptions) (rune, error)

type PauseOptions struct {
    EnterOnly, Inline bool
    Attribute *byte
    Deadline *time.Duration
}
```

## Description

Pass an empty message for the built-in prompt. By default any key resumes
and the prompt ends with CRLF. Extended keys return zero. Set `EnterOnly`
to require Enter. Set `Inline` to omit the newline. An optional PC attribute
temporarily colors the prompt. Plain terminals ignore it. Use `Deadline`
for an absolute timeout on the session clock.

## Return value

Returns the key as a Unicode character. Enter returns CR. Extended keys return NUL.
Inspect the result to implement special actions such as nonstop or abort.

## Errors

Expiry reports `ErrTimeout`. Invalid parameters and session failures are errors.

## Example

```go
gold := byte(14)
key, err := d.Pause("Continue?", od.PauseOptions{Inline: true, Attribute: &gold})
```

## See also

[Selection](Door-Select.md)
