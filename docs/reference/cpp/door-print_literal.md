# `door::print_literal` (C++20)

Display literal text in a temporary color where available.

## Synopsis

```cpp
void print_literal(std::string_view text, color foreground, color background = color::black);
```

## Description

The usual CP437 conversion policy applies before output.
Percent signs and color markup pass through literally. Control characters
still have their terminal effects. The previous text attribute is restored
after the write. If it was unknown, the library selects light gray on black
(attribute 7). Monochrome and plain callers receive just the text.

## Return value

No return value. Delivery to the remote terminal is unconfirmed.

## Errors

Session and text conversion errors are reported as for ordinary printing.

## Example

```cpp
d.print_literal("100%", opendoors::color::yellow);
```

## See also

[`supports_color`](door-supports_color.md), [`supports_cursor`](door-supports_cursor.md)
