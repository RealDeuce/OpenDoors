# `od_is_stream_socket()`

Check whether a numeric handle refers to a stream socket.

## Synopsis

```c
BOOL od_is_stream_socket(DWORD_PTR handle);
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

```c
od_control.od_use_socket = od_is_stream_socket(od_control.od_open_handle);
```

## See also

[Command-line options](od_parse_cmd_line.md)
