# `od_canvas_free()`

Release an independent grid.

## Synopsis

```c
void od_canvas_free(tODCanvas *canvas);
```

## Description

Free the contents and both frame histories once. Do not access the grid during or after release.

## Return value

None.

## Errors

A null pointer has no effect.

## Example

```c
od_canvas_free(frame);
```

## See also

[Terminal services](../../development/terminal-services.md)
