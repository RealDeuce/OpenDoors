# `od_fit_text()`

Fit counted CP437 text in place.

## Synopsis

```c
size_t od_fit_text(char *data, size_t length, size_t cells);
```

## Description

The helper drops C0 controls and DEL, removes leading spaces and keeps
at most the requested number of CP437 cells. It trims trailing spaces
from the result. Each printable CP437 byte occupies one cell. Printable
parts of escape sequences remain visible. Use literal output to avoid
interpretation of color markup.
The buffer must contain at least length bytes. Embedded zeros are
removed. The function writes no terminator.

## Return value

The number of output bytes at the start of the buffer.

## Errors

A null buffer returns zero.

## Example

```c
char label[] = "  Caller  ";
size_t n = od_fit_text(label, sizeof(label) - 1, 18);
od_disp(label, (INT)n, TRUE);
```

## See also

[Literal display](od_write_literal.md)
