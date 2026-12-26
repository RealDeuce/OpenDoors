# `Door.CanPage` (Go)

Check operator paging availability before asking for a reason.

## Synopsis

```go
func (d *Door) CanPage() (bool, error)
```

## Description

Use the active session's paging policy. Always and never policies
override the schedule. Hours use local time, include the opening minute
and exclude the closing minute. Earlier closing times span midnight.
Equal endpoints mean all day.

The query has no prompt or other terminal effects. Paging checks again
after collecting a reason. The schedule can change between calls.

## Return value

True when the current policy permits paging. The operator may still be away.

## Errors

A failed local time conversion makes scheduled paging unavailable.

## Example

```go
available, err := d.CanPage()
if err != nil { return err }
if available { return d.PageSysop() }
```

## See also

[Page the operator](Door-PageSysop.md)
