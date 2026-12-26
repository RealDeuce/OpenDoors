# `door::finish_page` (C++20)

Finish paginated output.

## Synopsis

```cpp
void door::finish_page(pager& page);
```

## Description

Pass the same pager used for the last chunk. A trailing carriage return
moves the cursor once. No additional prompt or newline is emitted, even
on a full page. Repeated calls are harmless. The line count is preserved.

## Return value

No value.

## Errors

Invalid arguments or session end throw `error`.

## Example

```cpp
d.finish_page(page);
```

## See also

[Page text](door-page_chunk.md)
