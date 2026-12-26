# `local_terminal::present` (C++20)

Paint the standalone editor.

## Synopsis

```cpp
void present(canvas& frame, canvas_mode mode = {});
```

## Description

Send changed runs since the last successful frame for this destination.
Use one target at a time. Select UTF-8, indexed color and wide glyphs
explicitly. Wide output requires UTF-8. The default projects to CP437
and classic color. No caller session is needed. The editor draws to its own console.

## Return value

Success even for an unchanged frame.

## Errors

Throws `error` for invalid options, an unavailable destination or output failure.

## Example

```cpp
editor.present(frame, {true, true, false});
```

## See also

[Terminal services](../../development/terminal-services.md)
