# `door::screen_generation` (C++20)

Detect output and size changes since a repaint.

## Synopsis

```cpp
std::pair<std::uint32_t, std::uint32_t> door::screen_generation() const;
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

Session errors throw `error`.

## Example

```cpp
auto before = d.screen_generation();
d.poll();
if (d.screen_generation().second != before.second) repaint();
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
