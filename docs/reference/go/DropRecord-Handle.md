# `DropRecord.Handle` (Go)

Read an inherited handle or socket number, including zero.

## Synopsis

```go
func (d *DropRecord) Handle() (uintptr, bool)
```

## Description

Read an inherited handle or socket number, including zero. A local placeholder, COM port or stdio stream has no inherited handle. This does not probe or adopt the descriptor.

## Return value

`(uintptr, bool)`. The boolean reports presence.

## Errors

No I/O. The original field text remains available.

## Example

```go
value, ok := record.Handle()
```

## See also

[Saved drop-file fields](DropRecord-Source.md)
