# `door_builder::run_from` (C++20)

Run a scoped session with a previously inspected record.

## Synopsis

```cpp
template<class F>
auto run_from(const drop_record& caller, F&& work) const;
```

## Description

Open the saved record with [open_from](door_builder-open_from.md), invoke
the callable with a door reference, then check shutdown even on exceptions.
The record's `source()` gives the original values. Editing its public
display copies has no effect. Use launch overrides to change startup.
The process still permits one initialization attempt.

## Return value

The callable result by value, or void. Return no references into session storage.

## Errors

Opening errors prevent invocation. A single error propagates. When the callable and shutdown both throw, `cleanup_error` retains both exceptions.

## Example

```cpp
auto caller = opendoors::drop_record::detect("door32.sys");
auto name = opendoors::door::builder().run_from(caller, [](opendoors::door& d) {
    return d.user().name;
});
```

## See also

[Scoped sessions](door_builder-run.md)
