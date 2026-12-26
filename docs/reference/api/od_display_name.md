# `od_display_name()`

Choose a label for the current caller.

## Synopsis

```c
const char *od_display_name(void);
```

## Description

Prefer a nonempty alias and fall back to the caller's name. This is
a display label. Use [source identity](od_get_launch_info.md) for new persistent records.
Fit the label before displaying it in a fixed-width field.
BBSDEV and UTF-8 DOORDROP fields need conversion before CP437 display.

## Return value

A borrowed string in the same encoding as the caller fields.

## Errors

Returns an empty string after shutdown.

## Example

```c
const char *label = od_display_name();
```

## See also

[Fit text](od_fit_text.md)
