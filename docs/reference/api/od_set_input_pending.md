# `od_set_input_pending()`

Report a complete input event held by an external decoder for replay.

## Synopsis

```c
void od_set_input_pending(BOOL pending);
```

## Description

An input adapter calls this with [`TRUE`](../constants/general.md#true) after saving an
event, for example the valid key following an incomplete UTF-8 sequence. This delays
disconnection on orderly socket EOF and Unix standard input EOF through calls to [`od_kernel()`](od_kernel.md).
Call it with [`FALSE`](../constants/general.md#false) when consuming or discarding
the event. A partial multibyte prefix alone does not qualify.

The flag belongs to the active session's sole decoder. It does not queue a byte,
disable other shutdown reasons or change the EOF policy. The language bindings
manage the flag automatically.

## Return value

None.
