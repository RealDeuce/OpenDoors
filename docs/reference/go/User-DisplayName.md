# `User.DisplayName` (Go)

Choose a caller label.

## Synopsis

```go
func (u User) DisplayName() string
```

## Description

Prefer a nonempty alias and fall back to the caller's name. This is
a display label. Keep using the caller ID for persistent records.
Fit the label before displaying it in a fixed-width field.

## Return value

The alias or name.

## Errors

No session access or error result.

## Example

```go
name := user.DisplayName()
```

## See also

[Caller snapshot](Door-User.md)
