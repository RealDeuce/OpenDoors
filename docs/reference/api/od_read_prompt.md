# `od_read_prompt()`

Read a line, a character or an ASCII answer.

## Synopsis

```c
INT od_read_prompt(char *buffer, WORD size, const char *choices,
    const tODReadOptions *options);
```

## Description

Use an active session and a [read options record](../types.md#todreadoptions).
Pass `NULL` for `choices` to edit a line. An empty string requests one
printable character or Enter (returned as CR). A nonempty string supplies
printable ASCII choices. Matching ignores ASCII case and returns the first
matching spelling. A default must match one of those choices.

Provide 2 to 65535 bytes including the terminator. For a single Unicode
character allow five bytes. Line capacity counts bytes in the requested
result encoding. Extra characters count toward overflow until erased.
Backspace removes excess characters first. At 65535 excess characters the
line remains invalid through its terminator. This also protects numeric
prompts from accepting a truncated prefix.

Set [`OD_READ_DISCARD`](../constants/input.md#od_read_discard) to
skip excess and unmappable characters without echoing them. Backspace
then removes the last accepted character. Numeric input remains strict.
With empty choices, [`OD_READ_CONTROLS`](../constants/input.md#od_read_controls)
also accepts control characters such as Backspace. Remote DEL (`0x7F`)
becomes an extended Delete key before the prompt sees it. The reader
skips extended keys and NUL. Cancellation takes precedence for
character events. The cancel code is a Unicode scalar. Zero disables it.
Cancelling on CR still pairs the LF on the next translated read from the
same source.

CR, LF and CRLF each complete a line. CR returns immediately. A subsequent
translated read skips a paired LF from the same source. Raw reads retain
every byte. Extended keys and unrelated controls are ignored. Echo uses
one CP437 cell per character, substituting `?` for unmappable Unicode.
Use [the session clock](od_get_time.md) for one deadline across the entire
operation. A deadline that has already passed consumes no input.

Use [`OD_READ_CP437_ONLY`](../constants/input.md#od_read_cp437_only) with empty choices to skip characters outside CP437 before echo or masking.
Skipped input leaves the absolute deadline unchanged. The filter
operates independently of control-key acceptance. It leaves line,
choice and numeric validation unchanged.

## Return value

Returns [`OD_READ_OK`](../constants/input.md#od_read_ok) with a terminated
result or a distinct timeout, cancellation, invalid response or error status.
Discard the buffer on any other result.

## Errors

Invalid arguments set [`ERR_PARAMETER`](../constants/errors.md#err_parameter).
An ended session also returns an error. Inspect the
[exit snapshot](od_get_exit_info.md) to identify shutdown.

## Example

```c
tODReadOptions options = {0};
char password[33];
options.flags = OD_READ_ECHO;
options.mask = '*';
if(od_read_prompt(password, sizeof(password), NULL, &options) == OD_READ_OK)
   check_password(password);
```

## See also

[`od_get_input_until()`](od_get_input_until.md), [`od_input_str()`](od_input_str.md)
