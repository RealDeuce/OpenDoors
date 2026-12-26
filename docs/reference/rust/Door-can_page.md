# `Door::can_page` (Rust)

Check operator paging availability before asking for a reason.

## Synopsis

```rust
pub fn can_page(&mut self) -> Result<bool>
```

## Description

Use the active session's paging policy. Always and never policies
override the schedule. Hours use local time, include the opening minute
and exclude the closing minute. Earlier closing times span midnight.
Equal endpoints mean all day.

The query has no prompt or other terminal effects. Paging checks again
after collecting a reason. The schedule can change between calls.

## Return value

True when the current policy permits paging. The operator may still be away.

## Errors

A failed local time conversion makes scheduled paging unavailable.

## Example

```rust
if d.can_page()? { d.page_sysop()?; }
```

## See also

[Page the operator](Door-page_sysop.md)
