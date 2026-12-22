# `door_builder::local` (C++20)

Force a local session and ignore launcher records.

## Synopsis

```cpp
door_builder& local();
```

## Description

This clears a previously selected drop path. Native startup skips drop-file discovery,
including `BBSDEV_DRP`. A subsequent drop-file option selects launcher mode again.
Local callers share the same reservation identity even if given different node
numbers. Use silent mode separately to suppress the name prompt.

## Return value

A reference to the same builder. Later calls can replace this setting.

## Errors

The setting itself succeeds. Remote-only transfers in a local session report
`errc::unsupported`.

## Example

```cpp
auto cfg = opendoors::door::builder().local().silent();
```

## See also

[`door_builder::drop_file`](door_builder-drop_file.md),
[`door_builder::silent`](door_builder-silent.md),
[`door::connection`](door-connection.md),
[`door_builder::open`](door_builder-open.md),
[C++ exceptions](index.md#errors)
