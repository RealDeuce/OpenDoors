# `is_stream_socket` (C++20)

Check whether a numeric handle refers to a stream socket.

## Synopsis

```cpp
bool is_stream_socket(std::uintptr_t handle);
```

## Description

Use this before initialization for a launcher that supplies one untyped
handle. The probe borrows the handle and leaves its blocking mode intact.
On Windows it balances its own Winsock startup and cleanup. Explicit
device and socket options still select their requested transports.

## Return value

True for a stream socket. A listening socket also qualifies. Check connection and ownership separately.

## Errors

Datagram sockets, devices, invalid values and failed queries return false. DOS always returns false.

## Example

```cpp
auto option = opendoors::is_stream_socket(id) ? "--socket" : "--handle";
```

## See also

[Command-line options](door_builder-parse_args.md)
