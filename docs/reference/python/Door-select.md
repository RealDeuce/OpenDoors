# `Door.select` (Python)

Choose an item from numbered pages on any terminal.

## Synopsis

```python
door.select(items: Sequence[str], *, page_size: int = 9,
            deadline: timedelta | None = None) -> int | None
```

## Description

Supply 1 to 65535 literal labels and a page size from 1 to 9.
Keep each label on one line. Fit untrusted names to printable cells first.
Numbering starts at 1 on each page. N and P move between pages when
available. Unavailable choices are ignored. Q and Escape cancel.

The optional deadline is absolute session time. The kernel continues servicing the session.

Use [one page at a time](Door-select_page.md) for larger collections or custom navigation text and colors.

## Return value

Returns the zero-based index in the original sequence. Cancellation returns None.

## Errors

Expiry reports `TimeoutError`. Invalid parameters and session failures are errors.

## Example

```python
i = door.select([r.name for r in rivals])
if i is not None:
    challenge(rivals[i])
```

## See also

[Pause](Door-pause.md)
