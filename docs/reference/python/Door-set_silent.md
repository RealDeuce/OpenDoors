# `Door.set_silent` (Python)

Change silent mode for the active session.

## Synopsis

```python
door.set_silent(silent: bool) -> None
```

## Description

Enable silent mode to suppress subsequent local presentation and operator
commands that honor the flag. Caller communication continues. Clearing the
flag does not create a display omitted at startup or repeat the name prompt. With `AsyncDoor`, use `await door.set_silent(True)`.

## Return value

Returns `None` on success.

## Errors

Pass a bool or receive `TypeError`. Closed or reentrant use raises `OwnershipError`.

## Example

```python
door.set_silent(True)
```

## See also

[`Door.poll`](Door-poll.md), [`od_set_silent()`](../api/od_set_silent.md)
