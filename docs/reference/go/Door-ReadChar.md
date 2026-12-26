# `Door.ReadChar` (Go)

Read one printable character or Enter.

## Synopsis

```go
func (d *Door) ReadChar(o ReadOptions) (rune, error)
```

## Description

The reader ignores extended keys and reports Enter as CR.

Set `Echo`, `Newline`, `Mask`, `NoEdit`, `Cancel` and `Deadline` in `ReadOptions`. The default is silent with no trailing newline. A valid mask is ignored when echo is off. A nonzero cancel code interrupts the read. Deadlines use absolute session time.

Set `ReadOptions.Controls` to accept Backspace and Ctrl-letter
characters. Remote DEL (`0x7F`) decodes to the extended Delete key and
is skipped, like Up. NUL is skipped. The cancel key takes precedence
for character events.

Use `ReadOptions.CP437Only` to skip characters outside CP437 before echo or masking.
Skipped input leaves the absolute deadline unchanged. The filter
operates independently of control-key acceptance. It leaves line,
choice and numeric validation unchanged.

Unmasked echo uses CP437. On UTF-8 input the result can contain
Unicode characters that echo as `?`. For example, `雪` echoes as `?`.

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
