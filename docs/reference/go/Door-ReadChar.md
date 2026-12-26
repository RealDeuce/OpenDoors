# `Door.ReadChar` (Go)

Read one printable character or Enter.

## Synopsis

```go
func (d *Door) ReadChar(o ReadOptions) (rune, error)
```

## Description

The reader ignores extended keys and reports Enter as CR.

Set `Echo`, `Newline`, `Mask`, `NoEdit`, `Cancel` and `Deadline` in `ReadOptions`. The default is silent with no trailing newline. A mask requires echo. A nonzero cancel code interrupts the read. Deadlines use absolute session time.

Set `ReadOptions.Controls` to also accept controls including Backspace and DEL. NUL and extended keys are skipped. The cancel key takes precedence.

## Return value

Returns the response and a nil error on success. Cancellation returns `ErrCancelled`.

## Errors

An expired deadline returns `ErrTimeout`. Invalid input returns `ErrInvalidInput`.

## Example

```go
key, err := d.ReadChar(opendoors.ReadOptions{})
```

## See also

[`od_read_prompt()`](../api/od_read_prompt.md)
