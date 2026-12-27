# `od_inspect_dropfile()`

Read a caller file by its known format or search a directory in preference order.

## Synopsis

```c
const char *od_inspect_dropfile(const char *path, INT mode,
    const INT *formats, WORD count, const tODCaller **result, INT *category,
    char *failed, size_t capacity, INT *reason);
```

## Description

Inspection preserves the original spelling, encoded bytes and account
identifier before clipping or case changes. The connection and endpoint
describe the source file before session overrides. See [Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller).

Keep the returned record alive until [od_init_from](od_init_from.md)
returns, then release it with [od_free_dropfile](od_free_dropfile.md).

DOOR32 inspection validates the first eleven lines. See
[line 9 minute syntax](../../guides/launcher-options.md#door32-minute-syntax)
for padding, signs and range limits. Trailing lines
must still fit the text reader's limits of 64 lines and 254 bytes per
line. By default the account must be a decimal number. Opting in permits
only an empty field as an alternative. The original ID and number stay
empty, distinct from `"0"`. The legacy session projects both to numeric zero. Combine the mode with [`OD_DROP_ALLOW_BLANK_ACCOUNT`](../constants/session.md#od_drop_allow_blank_account) to opt in.

Use [`OD_DROP_DETECT`](../constants/session.md#od_drop_detect) with a single expected format, including
[`NO_DOOR_FILE`](../constants/session.md#no_door_file) for unrestricted detection. Pass a recognized filename or a directory with one unambiguous match.
Use [`OD_DROP_READ`](../constants/session.md#od_drop_read) with a single concrete format or [`OD_DROP_SEARCH`](../constants/session.md#od_drop_search)
with a nonempty ordered list. Supply the number of elements in `count`.

Search ranks recognized filenames by the first matching format.
GAP, Wildcat and DoorWay share DOOR.SYS. The first of those formats
in the list ranks the filename. The parsed layout can match any
requested format. For example, requesting GAP then Wildcat accepts
a Wildcat file. Requesting only GAP rejects it. A duplicate at the
winning rank, malformed record or read error stops the search. An explicit read accepts any
basename and validates the requested layout. A nonstandard DORINFO
filename supplies no node.

## Return value

On success the function returns `NULL`, sets the optional category to
[`OD_DROP_OK`](../constants/session.md#od_drop_ok) and stores the record in `*result`.

## Errors

Failure clears the result and returns a static diagnostic. The optional
category output identifies [the cause](../constants/session.md#drop-file-inspection)
without requiring string comparisons.

On failure, an optional writable buffer receives the selected path, or
the directory if selection failed. Allow the input path length plus 16
bytes for a directory search. A nonempty buffer receives an empty string
when the path is unavailable or will not fit. The buffer must be separate
from the input. The optional reason receives the C runtime error number for
a missing or inaccessible file when available, otherwise zero.

## Example

```c
const INT order[] = {BBSDEVDRP, DOOR32SYS};
const tODCaller *caller;
INT category;
const char *why = od_inspect_dropfile(".", OD_DROP_SEARCH, order, 2,
    &caller, &category, NULL, 0, NULL);
if(!why) od_free_dropfile(caller);
```

## See also

[Inspecting a caller](../../guides/launcher-options.md#inspecting-a-caller)
