# `od_poll_input()`

Poll for a translated key without waiting for a partial sequence.

## Synopsis

```c
BOOL od_poll_input(tODInputEvent *event, WORD flags,
    DWORD *seconds, WORD *milliseconds);
```

## Description

An incomplete escape sequence stays buffered across polls. When no
continuation is queued, a poll returns without waiting for another byte.
A gap of 250 ms or more ends the sequence, even if both bytes are
queued before the next poll. A late byte starts the next event. An arrow
typed promptly still decodes as one key when polled late. Kernel servicing
and application callbacks still run. Keep them short for animation.
Clear input to discard unfinished sequences.

Arrival uses the session clock and records when OpenDoors queued the
last byte of a key. The kernel must run to observe incoming data. This
time can precede consumption and can follow transmission by the caller.

## Return value

True for a completed event. Optional seconds and milliseconds outputs
are only updated on success. Use the same flags as od_get_input.

## Errors

False for no event or failure. Clear od_error before polling to distinguish a failure.

## Example

```c
tODInputEvent key;
DWORD s;
WORD ms;
if(od_poll_input(&key, GETIN_UNICODE, &s, &ms))
   od_disp_str("Key received");
```

## See also

[Ordinary event read](od_get_input.md)
