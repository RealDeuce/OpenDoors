# `Door.ScreenGeneration` (Go)

Detect output and size changes since a repaint.

## Synopsis

```go
func (d *Door) ScreenGeneration() (local, remote uint32, err error)
```

## Description

Save a baseline for each destination immediately after drawing. Compare
for inequality before the next partial update. These unsigned 32-bit
counters wrap. A single operation can change either or both counters
more than once. Output attempts count even if a write later fails.
An idle poll alone leaves the counters unchanged.

Local changes track the local screen buffer (including silent mode) and
changes to measured console dimensions. Remote changes track output to
the caller, including raw writes, and changes to configured width or page
length. Chat, warnings and screen restoration can invalidate a frame.
OpenDoors cannot see output sent directly through other libraries. Mark
your cached frame invalid after such writes.

## Return value

The local and remote counters in that order.

## Errors

The last result reports session errors.

## Example

```go
local, remote, err := d.ScreenGeneration()
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
