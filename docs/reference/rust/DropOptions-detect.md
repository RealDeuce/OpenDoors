# `DropOptions::detect` (Rust)

Inspect a caller using explicit account validation options.

## Synopsis

```rust
pub fn detect(self, path: impl AsRef<Path>, expected: Option<DropFileFormat>) -> Result<DropRecord>
```

Related types · [`DropFileFormat`](types.md#dropfileformat) · [`DropOptions`](types.md#dropoptions) · [`DropRecord`](types.md#droprecord)

## Description

DOOR32 inspection validates the first eleven lines. Trailing lines
must still fit the text reader's limits of 64 lines and 254 bytes per
line. By default the account must be a decimal number. Opting in permits
only an empty field as an alternative. The original ID and number stay
empty, distinct from `"0"`. The legacy session projects both to numeric zero. Use [allow_blank_account](DropOptions-allow_blank_account.md) to opt in.

## Return value

An owned record for startup.

## Errors

The same errors as [the default operation](DropRecord-detect.md).

## Example

```rust
let record = DropOptions::default().allow_blank_account(true).detect("door32.sys", None)?;
```

## See also

[Default behavior](DropRecord-detect.md) · [Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller)
