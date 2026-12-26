# `Door.Pause` (Go)

Pause for any key or wait specifically for Enter.

## Synopsis

```go
func (d *Door) Pause(message string, enterOnly bool, o ReadOptions) (rune, error)
```

## Description

Print the literal message, wait and finish with CRLF. Pass an empty message to
use the built-in prompt. Enter-only mode uses the configured press-key
message by default. A CR, LF or CRLF counts as one Enter.

Only the absolute session deadline and pending CRLF state apply from
the read options. Input is silent. The kernel continues servicing the session.

See [PauseWith](Door-PauseWith.md) for inline and colored prompts.

## Return value

Returns the key as a Unicode character. Enter returns CR. Extended keys return NUL.
Inspect the result to implement special actions such as nonstop or abort.

## Errors

Expiry reports `ErrTimeout`. Invalid parameters and session failures are errors.

## Example

```go
key, err := d.Pause("Continue?", false, od.ReadOptions{})
if err != nil || key == 'q' { return err }
```

## See also

[Selection](Door-Select.md)
