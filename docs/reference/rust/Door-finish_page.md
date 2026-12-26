# `Door::finish_page` (Rust)

Finish paginated output.

## Synopsis

```rust
pub fn finish_page(&mut self, page: &mut Pager) -> Result<()>
```

Related type · [`Pager`](types.md#pager)

## Description

Pass the same pager used for the last chunk. A trailing carriage return
moves the cursor once. No additional prompt or newline is emitted, even
on a full page. Repeated calls are harmless. The line count is preserved.

## Return value

Unit on success.

## Errors

Invalid arguments or session end return an error.

## Example

```rust
d.finish_page(&mut page)?;
```

## See also

[Page text](Door-page_chunk.md)
