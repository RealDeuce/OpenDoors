# `Door.ReadInt` (Go)

Read a bounded signed 32-bit integer.

## Synopsis

```go
func (d *Door) ReadInt(minimum, maximum int32, o IntOptions) (int32, error)
```

## Description

Accept an optional sign and decimal digits within the inclusive bounds.
The line holds at most 11 characters including the sign. Leading zeroes
are decimal. Empty input selects a supplied default. The reader rejects
an entire out-of-range, nonnumeric or overlong line. For example, `0200`
cannot supply 20 to a prompt accepting 5 through 20.

By default an invalid response returns immediately. Supply an invalid-input
message to print it literally and retry. An empty message retries silently.
All attempts share the same absolute deadline. Echo and trailing newline
are independent and both default to off.

`IntOptions` embeds `ReadOptions`. A nil `Default` or `Invalid` pointer omits that option.

Use `IntOptions.InvalidAttribute` for a temporary PC attribute on the retry message.
Omit it to inherit the current color. Plain terminals receive literal text.

## Return value

Returns the integer and a nil error on success.

## Errors

Check for `ErrInvalidInput`, `ErrCancelled` and `ErrTimeout`.

## Example

```go
fallback, message := int32(11), "Enter 5 to 20. "
price, err := d.ReadInt(5, 20, opendoors.IntOptions{
    Default: &fallback, Invalid: &message,
})
```

## See also

[`od_read_integer()`](../api/od_read_integer.md)
