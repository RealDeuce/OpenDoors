# `Door.finish_page` (Python)

Finish paginated output.

## Synopsis

```python
def finish_page(self, page: Pager) -> None:
```

## Description

Pass the same pager used for the last chunk. A trailing carriage return
moves the cursor once. No additional prompt or newline is emitted, even
on a full page. Repeated calls are harmless. The line count is preserved.

## Return value

Returns `None`.

## Errors

Invalid values or session end raise an exception.

## Example

```python
door.finish_page(page)
```

## See also

[Page text](Door-page_chunk.md)
