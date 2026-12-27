# `Door::screen_generation` (Rust)

Detect output and size changes since a repaint.

## Synopsis

```rust
pub fn screen_generation(&mut self) -> Result<(u32, u32)>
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

Session errors are returned to the caller.

## Example

```rust
let (local, remote) = d.screen_generation()?;
```

## See also

[Common tasks across languages](../../guides/common-tasks.md)
