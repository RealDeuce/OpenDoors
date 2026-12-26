# `od_get_dropfile_transport()`

Classify an inspected connection without opening it.

## Synopsis

```c
BOOL od_get_dropfile_transport(const tODCaller *caller, tODTransport *transport);
```

## Description

Pass the original inspected record. The [transport](../types.md#todtransport)
describes the launch before overrides, normalization or hardware detection.
A local DOOR32 placeholder does not supply a handle. A serial COM port
does not represent an inherited descriptor. A rate with trailing line
settings remains available as [source text](od_get_dropfile_source.md).
This operation never adopts or probes the endpoint.

## Return value

True on success. Check each presence flag before using its numeric value.

## Errors

A null pointer or unsupported record fails without writing the output.

## Example

```c
tODTransport t;
if(od_get_dropfile_transport(caller, &t) && t.has_baud)
   printf("%lu", (unsigned long)t.baud);
```

## See also

[Inspect a caller](od_inspect_dropfile_ex.md)
