# `od_print_batch()`

Display literal text runs with one color restoration.

## Synopsis

```c
BOOL od_print_batch(const tODLiteralRun *runs, INT count);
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

True on success. A nonempty run needs a non-null data pointer.

## Errors

The function requires an active session. Invalid arguments set the parameter error.

## Example

```c
tODLiteralRun runs[] = {{"Price ", 6, 2}, {"$5", 2, 14}};
if(!od_print_batch(runs, 2)) return;
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
