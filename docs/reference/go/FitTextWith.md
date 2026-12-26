# `FitTextWith` (Go)

Substitute missing glyphs in a bounded CP437 label.

## Synopsis

```go
func FitTextWith(text string, cells int, replacement byte) string
```

## Description

Compose the 31 decomposed Latin accents representable in CP437 before
limiting the display width. This covers both spellings of Renée. For
full Unicode normalization, prepare NFC text in the application.
Unrepresentable characters and malformed UTF-8 use the replacement
byte, with zero meaning omit. C0 controls and DEL are always removed.
Leading and trailing ASCII spaces are trimmed. Choose the fallback for
an empty label according to the caller context. Keep the original ID
and name for storage.

## Return value

A Unicode string that fits the requested CP437 cells.

## Errors

Zero width yields empty text.

## Example

```go
label := od.FitTextWith(user.DisplayName(), 18, '?')
```

## See also

[Fit UTF-8](../api/od_fit_utf8.md)
