# `Door::sample_time` (Rust)

Read the effective budget and its session timestamp together.

## Synopsis

```rust
pub fn sample_time(&mut self) -> Result<(TimeBudget, Duration)>
```

Related type · [`TimeBudget`](types.md#timebudget)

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

```rust
let (budget, at) = door.sample_time()?;
```

## See also

[Budget rules](Door-effective_time.md), [Sherlock](../../guides/porting-6.5.md#sherlock)
