# `Door.ReadLineWith` (Go)

Read a Unicode line with configurable editing and echo.

## Synopsis

```go
func (d *Door) ReadLineWith(capacity int, o ReadOptions) (string, error)
```

## Description

Capacity is 1 through 65534 UTF-8 bytes. By default, overflow rejects the entire line.

Set `Echo`, `Newline`, `Mask`, `NoEdit`, `Cancel` and `Deadline` in `ReadOptions`. The default is silent with no trailing newline. A valid mask is ignored when echo is off. A nonzero cancel code interrupts the read. Deadlines use absolute session time.

Set `ReadOptions.Discard` to ignore excess and unrepresentable input. Backspace edits the last accepted character. Integer prompts remain strict.

## Return value

Returns the response and a nil error on success. Cancellation returns `ErrCancelled`.

## Errors

An expired deadline returns `ErrTimeout`. Invalid input returns `ErrInvalidInput`.

## Example

```go
secret, err := d.ReadLineWith(32, opendoors.ReadOptions{})
```

## See also

[`od_read_prompt()`](../api/od_read_prompt.md)
