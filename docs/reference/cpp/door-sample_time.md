# `door::sample_time` (C++20)

Read the effective budget and its session timestamp together.

## Synopsis

```cpp
std::pair<time_budget, duration> sample_time() const;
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

```cpp
auto [budget, at] = d.sample_time();
```

## See also

[Budget rules](door-effective_time.md), [Sherlock](../../guides/porting-6.5.md#sherlock)
