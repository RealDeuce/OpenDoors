# `Door::terminal` (Rust)

Copy the advertised screen dimensions and capabilities.

## Synopsis

```rust
pub fn terminal(&mut self) -> Result<Terminal>
```

## Description

The reported dimensions describe the session screen. A smaller active window can still
limit drawing. Check ANSI capability before cursor positioning. RIP capability is
independent. The effective encoding includes launcher overrides and governs remote
text input. Display cells remain CP437. Read a new snapshot to observe changed
settings.

## Return value

`Ok(Terminal)` with `columns` and `rows` as `u16`, `ansi` and `rip` as booleans and
`encoding` as `Encoding`.

## Errors

This reads the session state without probing the peer. Borrow the active door on the
opening thread. It cannot cross threads. An operation that triggers native shutdown
reports `Error::SessionEnded`.

## Example

`door` is a `&mut Door` in a function returning `opendoors::Result<()>`.

```rust
let t = door.terminal()?;
if t.ansi && t.columns >= 40 { door.set_cursor(0, 39)?; }
```

## See also

[`Door::connection`](Door-connection.md),
[`Door::set_cursor`](Door-set_cursor.md),
[`Door::read_line`](Door-read_line.md),
[Rust errors](index.md#errors)
