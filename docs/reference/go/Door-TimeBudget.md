# `Door.TimeBudget` (Go)

Read the effective budget and its session timestamp together.

## Synopsis

```go
func (d *Door) TimeBudget() (TimeBudget, error)
```

## Description

`SampledAt` is the elapsed session time used to compare active limits.
The remaining duration rounds up to whole seconds. Adding that duration to
the timestamp can overshoot a precise deadline by less than one second.
Use the original deadline for enforcement. Civil BBS deadlines still use
wall time. Sampling does not poll the kernel or consume time.

## Return value

The budget contains the remaining duration, limiting source and elapsed
session time at the sample. Unlimited time reports zero with a distinct
source. Whole-second ties favor the host, then the BBS balance or startup
cap, then the door deadline. Inactivity is independent.

## Errors

Requires an active session.

## Example

Check a millisecond-aligned session deadline previously passed to
[SetDoorDeadline](Door-SetDoorDeadline.md). Compare only when the door
deadline is the limiting clock. The sample and deadline use the same
origin. If 1.25 seconds remain, the budget reports 2 seconds.

```go
func checkDeadline(d *od.Door, deadline time.Duration) error {
    budget, err := d.TimeBudget()
    if err != nil {
        return err
    }
    if budget.Source != od.TimeDoor {
        return nil
    }
    left := max(deadline-budget.SampledAt, 0)
    rounded := (left + time.Second - 1) / time.Second * time.Second
    if budget.Remaining != rounded {
        return fmt.Errorf("got %v at %v, expected %v", budget.Remaining, budget.SampledAt, rounded)
    }
    return nil
}
```

Use `fmt`, `time` and the import alias `od`. A shorter host limit or a
whole-second tie can select a different source. Keep the original deadline
for enforcement and check `od.TimeUnlimited` before interpreting zero.

## See also

[Budget rules](../api/od_get_time_budget.md), [Session deadline example](../../guides/common-tasks.md#set-a-session-deadline)
