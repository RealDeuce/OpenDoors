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
A byte replayed entirely from the binding after malformed UTF-8 can
have a zero timestamp. A completed UTF-8 character uses its final byte.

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
