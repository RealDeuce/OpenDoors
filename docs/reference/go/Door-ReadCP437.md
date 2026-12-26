# `Door.ReadCP437` (Go)

Read a line of CP437 bytes.

## Synopsis

```go
func (d *Door) ReadCP437(capacity int, o ReadOptions) ([]byte, error)
```

## Description

Capacity is 1 through 65534 CP437 bytes. By default, overflow or an unmappable character rejects the entire line.

Set `Echo`, `Newline`, `Mask`, `NoEdit`, `Cancel` and `Deadline` in `ReadOptions`. The default is silent with no trailing newline. A valid mask is ignored when echo is off. A nonzero cancel code interrupts the read. Deadlines use absolute session time.

Set `ReadOptions.Discard` to ignore excess and unrepresentable input. Backspace edits the last accepted character. Integer prompts remain strict.

## Return value

Returns the response and a nil error on success. Cancellation returns `ErrCancelled`.

## Errors

An expired deadline returns `ErrTimeout`. Invalid input returns `ErrInvalidInput`.

## Example

```go
data, err := d.ReadCP437(18, opendoors.ReadOptions{})
```

## See also

[`od_read_prompt()`](../api/od_read_prompt.md)
