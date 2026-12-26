# `fit_text` (C++20)

Fit a label to a fixed number of text cells.

## Synopsis

```cpp
std::string fit_text(std::string_view text, std::size_t cells);
std::string fit_text(std::string_view text, std::size_t cells, unsigned char replacement);
```

## Description

For individual cells, `opendoors::cp437_to_unicode(unsigned char)`
returns a `char32_t`. Its inverse `opendoors::unicode_to_cp437(char32_t)`
returns `std::optional<unsigned char>`, empty for unrepresentable scalars.
Both work before initialization.

The helper drops C0 controls and DEL, removes leading spaces and keeps
at most the requested number of CP437 cells. It trims trailing spaces
from the result. Each printable CP437 byte occupies one cell. Printable
parts of escape sequences remain visible. Use literal output to avoid
interpretation of color markup.
Characters outside CP437 are omitted. The result is ordinary Unicode
text for use with literal printing.

Compose the 31 decomposed Latin accents representable in CP437 before
limiting the display width. This covers both spellings of Renée. For
full Unicode normalization, prepare NFC text in the application.
Unrepresentable characters and malformed UTF-8 use the replacement
byte, with zero meaning omit. C0 controls and DEL are always removed.
Leading and trailing ASCII spaces are trimmed. Choose the fallback for
an empty label according to the caller context. Keep the original ID
and name for storage.

## Return value

A string of at most the specified width.

## Errors

A zero width produces an empty string.

## Example

```cpp
d.print(opendoors::fit_text(d.user().display_name(), 18));
```

## See also

[Native text fitting](../api/od_fit_text.md)
