# `od_write_literal()`

Display literal text in a temporary color where available.

## Synopsis

```c
void od_write_literal(const char *data, INT size, INT attribute);
```

## Description

Pass a counted CP437 buffer and an IBM PC attribute from 0 through 255.
Percent signs and color markup pass through literally. Control characters
still have their terminal effects. The previous text attribute is restored
after the write. If it was unknown, the library selects light gray on black
(attribute 7). Monochrome and plain callers receive just the text.

## Return value

No return value. Delivery to the remote terminal is unconfirmed.

## Errors

A null buffer, negative size or invalid attribute sets ERR_PARAMETER.

## Example

```c
od_write_literal("100%", 4, 14);
```

## See also

[`od_supports_color`](od_supports_color.md), [`od_supports_cursor`](od_supports_cursor.md)
