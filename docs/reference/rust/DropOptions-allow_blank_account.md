# `DropOptions::allow_blank_account` (Rust)

Control DOOR32 account validation.

## Synopsis

```rust
pub fn allow_blank_account(self, allow: bool) -> Self
```

Related type · [`DropOptions`](types.md#dropoptions)

## Description

DOOR32 inspection validates the first eleven lines. Trailing lines
must still fit the text reader's limits of 64 lines and 254 bytes per
line. By default the account must be a decimal number. Opting in permits
only an empty field as an alternative. The original ID and number stay
empty, distinct from `"0"`. The legacy session projects both to numeric zero.

## Return value

The updated options.

## Errors

None.

## Example

```rust
let options = DropOptions::default().allow_blank_account(true);
```

## See also

[Read a file](DropOptions-read.md)
