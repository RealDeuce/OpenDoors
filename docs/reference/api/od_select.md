# `od_select()`

Choose an item from numbered pages on any terminal.

## Synopsis

```c
INT od_select(WORD *index, const char *const *items, WORD count,
    WORD page_size, const tODReadOptions *options);
```

## Description

Supply 1 to 65535 literal labels and a page size from 1 to 9.
Keep each label on one line. Fit untrusted names to printable cells first.
Numbering starts at 1 on each page. N and P move between pages when
available. Unavailable choices are ignored. Q and Escape cancel.

Only the absolute session deadline and pending CRLF state apply from
the read options. Input is silent. The kernel continues servicing the session.

Use [one page at a time](od_select_page.md) for larger collections or custom navigation text and colors.

## Return value

On OD_READ_OK the output pointer receives the zero-based index in the original sequence. Cancellation returns OD_READ_CANCELLED.

## Errors

Expiry reports [`OD_READ_TIMEOUT`](../constants/input.md#od_read_timeout). Invalid parameters and session failures are errors. See [prompt results](../constants/input.md#prompt-flags-and-results).
Pass non-null options and output pointers. Strings use CP437.

## Example

```c
WORD index;
tODReadOptions o = {0};
const char *labels[] = {"Ada", "Rene"};
if(od_select(&index, labels, 2, 2, &o) == OD_READ_OK)
   challenge(index);
```

## See also

[Pause](od_pause.md)
