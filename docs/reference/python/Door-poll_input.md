# `Door.poll_input` (Python)

Poll for a translated key without waiting for a partial sequence.

## Synopsis

```python
door.poll_input() -> TimedInput | None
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
A byte replayed entirely from the binding after malformed UTF-8 can
have a zero timestamp. A completed UTF-8 character uses its final byte.

## Return value

A [TimedInput](types.md#timedinput) or None.

## Errors

The same session, encoding and connection errors apply as for an ordinary event read.

## Example

```python
if key := door.poll_input():
    handle(key.event, key.arrival)
```

## See also

[Ordinary event read](Door-read_event.md)
