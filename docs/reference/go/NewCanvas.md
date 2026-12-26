# `NewCanvas` (Go)

Allocate an independent retained grid.

## Synopsis

```go
func NewCanvas(columns, rows int) (*Canvas, error)
```

## Description

Start with spaces in PC attribute 7. Dimensions are positive and fit
16 bits. The grid holds at most 1,048,576 cells. A 16-bit DOS allocation
also has to fit three copies of the grid in 60,000 bytes. No terminal or
door is required.

## Return value

An owned grid.

## Errors

Returns an error for invalid dimensions or allocation failure.

## Example

```go
frame, err := od.NewCanvas(80, 24)
if err != nil { return err }
defer frame.Close()
```

## See also

[Terminal services](../../development/terminal-services.md)
