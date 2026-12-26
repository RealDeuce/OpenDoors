# `od_read_integer()`

Read a signed 32-bit decimal integer.

## Synopsis

```c
INT od_read_integer(INT32 *result, INT32 minimum, INT32 maximum,
    const char *invalid, const tODReadOptions *options);
```

## Description

Accept an optional sign and decimal digits within the inclusive bounds.
The line holds at most 11 characters including the sign. Leading zeroes
are decimal. Empty input selects a supplied default. The reader rejects
an entire out-of-range, nonnumeric or overlong line. For example, `0200`
cannot supply 20 to a prompt accepting 5 through 20.

By default an invalid response returns immediately. Supply an invalid-input
message to print it literally and retry. An empty message retries silently.
All attempts share the same absolute deadline. Echo and trailing newline
are independent and both default to off.

Set [`OD_READ_DEFAULT`](../constants/input.md#od_read_default) in the [read options](../types.md#todreadoptions)
to enable `default_value`. Use a CP437 string or `NULL` for `invalid`.

## Return value

Only [`OD_READ_OK`](../constants/input.md#od_read_ok) changes `*result`.
The other [prompt results](../constants/input.md#prompt-flags-and-results)
distinguish invalid input, cancellation, deadline and error.

## Errors

Reversed bounds and defaults outside the range set
[`ERR_PARAMETER`](../constants/errors.md#err_parameter) before any input.

## Example

```c
INT32 price;
tODReadOptions options = {0};
options.flags = OD_READ_DEFAULT | OD_READ_ECHO | OD_READ_NEWLINE;
options.default_value = 11;
if(od_read_integer(&price, 5, 20, "Enter 5 to 20. ", &options) == OD_READ_OK)
   save_price(price);
```

## See also

[Styled retry messages](od_read_integer_styled.md)

[`od_read_prompt()`](od_read_prompt.md)
