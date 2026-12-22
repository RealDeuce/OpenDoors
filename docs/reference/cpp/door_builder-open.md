# `door_builder::open` (C++20)

Initialize OpenDoors and take ownership of the session.

## Synopsis

```cpp
door open() const;
```

## Description

Use one session per process. Validation precedes the native initialization claim.
After that claim, even failed startup uses the only attempt. Some fatal V6 startup
errors exit the process directly. Use the opening thread. A different thread raises
`errc::wrong_thread`. Startup discovers caller information unless local mode is
forced, opens configured services and installs hooks. Do not access native globals,
initialize another wrapper or leave guards alive after the owner. The object cannot be
copied or moved. Initialize the variable directly from the returned prvalue.

## Return value

A live `opendoors::door`. Its destructor attempts a nonthrowing return to the BBS.

## Errors

Bad settings can report `errc::invalid_argument` or `errc::encoding`. A second attempt
reports `errc::already_initialized`. Startup failures include `errc::initialization`
and native log errors.

## Example

```cpp
auto d = opendoors::door::builder().program("Quiz", "1").local().silent().open();
d.println("Ready");
d.finish();
```

## See also

[`door_builder::run`](door_builder-run.md),
[`door::finish`](door-finish.md),
[`door::hangup`](door-hangup.md),
[`od_init`](../api/od_init.md),
[C++ exceptions](index.md#errors)
