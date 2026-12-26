# `DropRecord.Transport` (Go)

Identify the declared connection method before overrides.

## Synopsis

```go
func (d *DropRecord) Transport() DropTransport
```

## Description

Identify the declared connection method before overrides. Unknown or missing tokens give the unknown variant.

## Return value

`DropTransport`.

## Errors

No I/O. The original field text remains available.

## Example

```go
value := record.Transport()
```

## See also

[Saved drop-file fields](DropRecord-Source.md)
