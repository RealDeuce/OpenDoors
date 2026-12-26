# `od_pause()`

Pause for any key or wait specifically for Enter.

## Synopsis

```c
INT od_pause(DWORD *key, const char *message, BOOL enter_only,
    const tODReadOptions *options);
```

## Description

Print the literal message, wait and finish with CRLF. Pass NULL to
use the built-in prompt. Enter-only mode uses the configured press-key
message by default. A CR, LF or CRLF counts as one Enter.

Only the absolute session deadline and pending CRLF state apply from
the read options. Input is silent. The kernel continues servicing the session.

## Return value

On OD_READ_OK the output pointer receives the key as a Unicode character. Enter returns CR. Extended keys return NUL.
Inspect the result to implement special actions such as nonstop or abort.

## Errors

Expiry reports [`OD_READ_TIMEOUT`](../constants/input.md#od_read_timeout). Invalid parameters and session failures are errors. See [prompt results](../constants/input.md#prompt-flags-and-results).
Pass non-null options and output pointers. Strings use CP437.

## Example

```c
DWORD key;
tODReadOptions o = {0};
if(od_pause(&key, "Continue?", FALSE, &o) == OD_READ_OK && key == 'q')
   return;
```

## See also

[Selection](od_select.md)
