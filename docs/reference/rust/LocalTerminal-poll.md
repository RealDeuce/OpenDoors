# `LocalTerminal::poll` (Rust)

Read a local key.

## Synopsis

```rust
pub fn poll(&mut self) -> Result<Option<Key>>
```

Related types · [`Key`](types.md#key) · [`LocalTerminal`](types.md#localterminal)

## Description

Poll without waiting. An unfinished key can require additional polls.
Unix decodes UTF-8 and recognizes SS3 End (`ESC O F`). Ctrl-H
returns Backspace. DEL (`0x7F`) returns Backspace when the original
terminal erase setting (`VERASE`) is DEL. Otherwise it returns extended
Delete. Forward Delete (`ESC [ 3 ~`) always returns extended Delete.
Windows reads console key events. No operator hotkeys or session timers run.

## Return value

A key when available. An empty result or false ready flag indicates no complete key.

## Errors

Returns an error if the console read fails.

## Example

```rust
let key = t.poll()?;
```

## See also

[Standalone terminals](../../development/terminal-services.md)
