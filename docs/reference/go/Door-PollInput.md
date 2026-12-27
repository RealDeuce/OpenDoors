# `Door.PollInput` (Go)

Poll for a translated key without waiting for a partial sequence.

## Synopsis

```go
func (d *Door) PollInput() (TimedInput, bool, error)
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
A key replayed after malformed UTF-8 keeps its original arrival time.
Zero is a valid arrival time at the start of a session.

With automatic carrier detection, keep polling after an empty result.
The peer can close while the decoder is still waiting to distinguish a
final Escape from an extended key. The kernel delivers pending input
before reporting `ErrSessionEnded` with a carrier-loss exit reason.
With carrier detection disabled, an empty read that observes a lost
remote carrier can report `ErrDisconnected` while the session remains active.
A final Escape can still be pending. Continue polling through the
sequence timeout to retrieve it before closing the session.
A blocking [ReadInputUntil](Door-ReadInputUntil.md) can wait until its
deadline when no input arrives and the application controls shutdown.

## Return value

A TimedInput containing Event and Arrival (time.Duration). The boolean
is false when there is no complete event.

## Errors

The same session, encoding and connection errors apply as for an ordinary event read.

## Example

```go
key, ok, err := d.PollInput()
if err != nil { return err }
if ok { handle(key.Event, key.Arrival) }
```

## See also

[Ordinary event read](Door-PollEvent.md)
