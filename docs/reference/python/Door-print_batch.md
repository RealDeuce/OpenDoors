# `Door.print_batch` (Python)

Display literal text runs with one color restoration.

## Synopsis

```python
def print_batch(self, runs: Sequence[tuple[str, int]]) -> None:
```

## Description

Pair each run with a PC attribute (background in the high nibble,
foreground in the low nibble). Empty runs have no effect. On plain
terminals the same text appears without color codes. No format strings
or color markup are interpreted. As with ordinary literal output, keep
terminal control characters out of untrusted labels.

All runs are prepared before display. Adjacent runs with matching colors
share the same attribute. At the end the previous color returns, or
light gray on black if unknown. Supply complete line endings within a
run. The call is synchronous. Subsequent prompts can use normal input
operations without an extra batch flush.

## Return value

Returns `None`.

## Errors

Invalid values or session end raise an exception.

## Example

```python
door.print_batch([("Price ", Color.GREEN), ("$5", Color.YELLOW)])
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
