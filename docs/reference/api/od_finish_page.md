# `od_finish_page()`

Finish paginated output.

## Synopsis

```c
BOOL od_finish_page(tODPager *page);
```

## Description

Pass the same pager used for the last chunk. A trailing carriage return
moves the cursor once. No additional prompt or newline is emitted, even
on a full page. Repeated calls are harmless. The line count is preserved.

## Return value

True on success.

## Errors

The function requires an active session. Invalid arguments set the parameter error.

## Example

```c
if(!od_finish_page(&page)) return;
```

## See also

[Page text](od_page_chunk.md)
