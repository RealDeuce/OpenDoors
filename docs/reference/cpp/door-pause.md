# `door::pause` (C++20)

Pause for any key or wait specifically for Enter.

## Synopsis

```cpp
char32_t pause(std::string_view message = {}, bool enter_only = false,
    read_options options = {});
char32_t pause(std::string_view message, bool enter_only, read_options options,
    bool newline, std::optional<unsigned char> attribute = {});
```

## Description

Print the literal message, wait and finish with CRLF. Pass an empty message to
use the built-in prompt. Enter-only mode uses the configured press-key
message by default. A CR, LF or CRLF counts as one Enter.

Only the absolute session deadline and pending CRLF state apply from
the read options. Input is silent. The kernel continues servicing the session.

Pass `false` for `newline` to stay on the current line. An optional
PC attribute colors just the prompt. Plain terminals ignore it.

## Return value

Returns the key as a Unicode character. Enter returns CR. Extended keys return NUL.
Inspect the result to implement special actions such as nonstop or abort.

## Errors

Expiry reports `errc::timeout`. Invalid parameters and session failures are errors.

## Example

```cpp
if (d.pause("Continue?") == U'q') return;
```

## See also

[Selection](door-select.md)
