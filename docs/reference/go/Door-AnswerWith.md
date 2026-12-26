# `Door.AnswerWith` (Go)

Choose a printable ASCII answer with an optional default.

## Synopsis

```go
func (d *Door) AnswerWith(choices string, fallback rune, o ReadOptions) (rune, error)
```

## Description

Matching ignores ASCII case and returns the spelling in the supplied choices. The default must be a listed choice.

Set `Echo`, `Newline`, `Mask`, `NoEdit`, `Cancel` and `Deadline` in `ReadOptions`. Zero fallback disables Enter. The default is silent with no trailing newline. A valid mask is ignored when echo is off. A nonzero cancel code interrupts the read. Deadlines use absolute session time.

## Return value

Returns the response and a nil error on success. Cancellation returns `ErrCancelled`.

## Errors

An expired deadline returns `ErrTimeout`. Invalid input returns `ErrInvalidInput`.

## Example

```go
choice, err := d.AnswerWith("PQ", 'P', opendoors.ReadOptions{Echo: true})
```

## See also

[`od_read_prompt()`](../api/od_read_prompt.md)
