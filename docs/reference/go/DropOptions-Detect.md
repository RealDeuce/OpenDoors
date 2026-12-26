# `DropOptions.Detect` (Go)

Inspect a caller using explicit account validation options.

## Synopsis

```go
func (o DropOptions) Detect(path string, expected DropFormat) (*DropRecord, error)
```

## Description

DOOR32 inspection validates the first eleven lines. Trailing lines
must still fit the text reader's limits of 64 lines and 254 bytes per
line. By default the account must be a decimal number. Opting in permits
only an empty field as an alternative. The original ID and number stay
empty, distinct from `"0"`. The legacy session projects both to numeric zero. Set `AllowBlankAccount` to true to opt in.

## Return value

An owned record for startup.

## Errors

The same errors as [the default operation](InspectDropFile.md).

## Example

```go
record, err := od.DropOptions{AllowBlankAccount: true}.Detect("door32.sys", od.DropNone)
if err != nil { return err }
return (od.ConfigEx{Record: record}).Run(play)
```

## See also

[Default behavior](InspectDropFile.md) · [Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller)
