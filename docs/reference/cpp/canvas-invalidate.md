# `canvas::invalidate` (C++20)

Invalidate one destination.

## Synopsis

```cpp
void invalidate(destination target);
```

## Description

Force the next presentation on that destination to redraw the visible
grid after external output. The other destination retains its baseline.

## Return value

Success after marking the destination.

## Errors

Throws `error` if the target is not a single destination.

## Example

```cpp
frame.invalidate(opendoors::destination::remote);
```

## See also

[Terminal services](../../development/terminal-services.md)
