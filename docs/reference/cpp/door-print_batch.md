# `door::print_batch` (C++20)

Display literal text runs with one color restoration.

## Synopsis

```cpp
void door::print_batch(std::span<const literal_run> runs);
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

No value.

## Errors

Invalid arguments or session end throw `error`.

## Example

```cpp
opendoors::literal_run runs[] = {{"Price ", 2}, {"$5", 14}};
d.print_batch(runs);
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
