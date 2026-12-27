# `od_screen_generation()`

Detect output and size changes since a repaint.

## Synopsis

```c
DWORD od_screen_generation(BOOL remote);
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

The remote counter for true and the local counter for false.

## Errors

Read from the thread that owns the session. There is no error sentinel.

## Example

```c
DWORD baseline = od_screen_generation(TRUE);
od_kernel();
if(baseline != od_screen_generation(TRUE)) repaint();
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
