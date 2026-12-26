# `IsStreamSocket` (Go)

Check whether a numeric handle refers to a stream socket.

## Synopsis

```go
func IsStreamSocket(handle uintptr) bool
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

```go
option := "--handle"
if od.IsStreamSocket(id) { option = "--socket" }
```

## See also

[Command-line options](Config-RegisterFlags.md)
