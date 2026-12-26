# `Door.SampleTime` (Go)

Read the effective budget and its session timestamp together.

## Synopsis

```go
func (d *Door) SampleTime() (TimeBudget, time.Duration, error)
```

## Description

The timestamp is the elapsed session time used to compare active limits.
The remaining duration rounds up to whole seconds. Adding that duration to
the timestamp can overshoot a precise deadline by less than one second.
Use the original deadline for enforcement. Civil BBS deadlines still use
wall time. Sampling does not poll the kernel or consume time.

## Return value

The same source and remaining seconds as the effective time query, plus the sample time. Unlimited time reports zero with a distinct source.

## Errors

Requires an active session.

## Example

```go
budget, at, err := d.SampleTime()
```

## See also

[Budget rules](Door-EffectiveTime.md), [Sherlock](../../guides/porting-6.5.md#sherlock)
