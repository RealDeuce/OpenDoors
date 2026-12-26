# `od_fit_utf8()`

Fit a UTF-8 label into counted CP437 cells.

## Synopsis

```c
size_t od_fit_utf8(char *data, size_t length, size_t cells, BYTE replacement);
```

## Description

Supply a writable UTF-8 buffer with a counted byte length. Output overwrites the beginning of this buffer. No terminator is added.

Compose the 31 decomposed Latin accents representable in CP437 before
limiting the display width. This covers both spellings of Renée. For
full Unicode normalization, prepare NFC text in the application.
Unrepresentable characters and malformed UTF-8 use the replacement
byte, with zero meaning omit. C0 controls and DEL are always removed.
Leading and trailing ASCII spaces are trimmed. Choose the fallback for
an empty label according to the caller context. Keep the original ID
and name for storage.

## Return value

Number of CP437 bytes left in the buffer.

## Errors

NULL input yields zero.

## Example

```c
char name[] = "Rene\314\201e";
size_t n = od_fit_utf8(name, sizeof(name) - 1, 18, '?');
od_disp(name, (INT)n, TRUE);
```

## See also

[Fit CP437](od_fit_text.md)
