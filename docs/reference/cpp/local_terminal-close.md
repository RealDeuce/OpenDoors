# `local_terminal::close` (C++20)

Release the local console.

## Synopsis

```cpp
void close();
```

## Description

Restore the saved input mode and original display and release all owned
handles. Even if a restoration step fails the handle can no longer be used.
Explicit close lets the caller detect the failure.

## Return value

No data on success.

## Errors

Throws `error` if restoration fails.

## Example

```cpp
t.close();
```

## See also

[Standalone terminals](../../development/terminal-services.md)
