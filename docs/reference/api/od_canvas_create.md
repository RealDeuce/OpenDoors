# `od_canvas_create()`

Allocate an independent retained grid.

## Synopsis

```c
tODCanvas *od_canvas_create(WORD columns, WORD rows);
```

## Description

Start with spaces in PC attribute 7. Dimensions are positive and fit
16 bits. The grid holds at most 1,048,576 cells. A 16-bit DOS allocation
also has to fit three copies of the grid in 60,000 bytes. No terminal or
door is required.

## Return value

An owned pointer. Release it with [od_canvas_free](od_canvas_free.md).

## Errors

Invalid dimensions or allocation failure return NULL.

## Example

```c
tODCanvas *frame = od_canvas_create(80, 24);
```

## See also

[Terminal services](../../development/terminal-services.md)
