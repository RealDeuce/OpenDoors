# `Door.pause` (Python)

Pause for any key or wait specifically for Enter.

## Synopsis

```python
door.pause(message: str = "", *, enter_only: bool = False,
           deadline: timedelta | None = None) -> str
```

## Description

Print the literal message, wait and finish with CRLF. Pass an empty message to
use the built-in prompt. Enter-only mode uses the configured press-key
message by default. A CR, LF or CRLF counts as one Enter.

The optional deadline is absolute session time. The kernel continues servicing the session.

## Return value

Returns the key as a Unicode character. Enter returns CR. Extended keys return NUL.
Inspect the result to implement special actions such as nonstop or abort.

## Errors

Expiry reports `TimeoutError`. Invalid parameters and session failures are errors.

## Example

```python
key = door.pause("Already installed. Press any key.")
```

## See also

[Selection](Door-select.md)
