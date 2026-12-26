# `DropRecord.BaudRate` (Go)

Read the numeric baud field before session normalization.

## Synopsis

```go
func (d *DropRecord) BaudRate() (uint32, bool)
```

## Description

Read the numeric baud field before session normalization. Zero is a valid reported rate. Nonnumeric or absent fields have no value.

## Return value

`(uint32, bool)`. The boolean reports presence.

## Errors

No I/O. The original field text remains available.

## Example

```go
value, ok := record.BaudRate()
```

## See also

[Saved drop-file fields](DropRecord-Source.md)
