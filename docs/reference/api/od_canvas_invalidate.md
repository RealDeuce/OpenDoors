# `od_canvas_invalidate()`

Invalidate one destination.

## Synopsis

```c
void od_canvas_invalidate(tODCanvas *canvas, BOOL remote);
```

## Description

Force the next presentation on that destination to redraw the visible
grid after external output. The other destination retains its baseline.

## Return value

None.

## Errors

A null pointer has no effect.

## Example

```c
od_canvas_invalidate(frame, TRUE);
```

## See also

[Terminal services](../../development/terminal-services.md)
