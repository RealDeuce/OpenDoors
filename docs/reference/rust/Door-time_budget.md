# `Door::time_budget` (Rust)

Read the effective budget and its session timestamp together.

## Synopsis

```rust
pub fn time_budget(&mut self) -> Result<TimeBudget>
```

Related type · [`TimeBudget`](types.md#timebudget)

## Description

`sampled_at` is the elapsed session time used to compare active limits.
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

```rust
let budget = door.time_budget()?;
```

## See also

[Budget rules](../api/od_get_time_budget.md), [Session deadline example](../../guides/common-tasks.md#set-a-session-deadline)
