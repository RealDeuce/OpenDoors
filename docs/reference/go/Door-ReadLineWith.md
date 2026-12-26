# `Door.ReadLineWith` (Go)

Read a Unicode line with configurable editing and echo.

## Synopsis

```go
func (d *Door) ReadLineWith(capacity int, o ReadOptions) (string, error)
```

## Description

Capacity is 1 through 65534 UTF-8 bytes. By default, overflow rejects the entire line.

Set `Echo`, `Newline`, `Mask`, `NoEdit`, `Cancel` and `Deadline` in `ReadOptions`. The default is silent with no trailing newline. A valid mask is ignored when echo is off. Set the cancel character using a Go rune. Zero disables cancellation. Cancelling on CR consumes a paired LF on the next translated read from that source. Deadlines use absolute session time.

Set `ReadOptions.Discard` to ignore excess and unrepresentable input. Backspace edits the last accepted character. Integer prompts remain strict.

Unmasked echo uses CP437. On UTF-8 input the result can contain
Unicode characters that echo as `?`. For example, `雪` echoes as `?`.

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
