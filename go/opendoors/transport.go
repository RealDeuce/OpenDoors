package opendoors

import (
	"errors"
	"math"
	"os"
	"time"

	"github.com/RealDeuce/OpenDoors/go/opendoors/internal/native"
)

// WaitForever requests an indefinite wait for a raw operation or reservation.
// Zero requests a single attempt. Finite waits may be up to 4,294,967,294
// milliseconds and are rounded up to whole milliseconds.
const WaitForever time.Duration = -1

// ErrTimeout indicates that an I/O or reservation wait expired.
var ErrTimeout = os.ErrDeadlineExceeded

func waitMillis(timeout time.Duration) (uint32, error) {
	if timeout == WaitForever {
		return native.Forever, nil
	}
	return milliseconds(timeout)
}

// ReadRaw reads remote bytes after transport framing but before key or
// character decoding. Wait for the first byte, then drain immediately
// available bytes. A retained UTF-8 prefix is returned first.
// See [WaitForever] for timeout limits.
func (d *Door) ReadRaw(p []byte, timeout time.Duration) (int, error) {
	ms, err := waitMillis(timeout)
	if err != nil {
		return 0, err
	}
	s, err := d.enter()
	if err != nil {
		return 0, err
	}
	defer s.mu.Unlock()
	if len(p) == 0 {
		return 0, nil
	}
	if s.decoder.replay != nil {
		return 0, ErrUnsupported
	}
	if native.Local() {
		return 0, ErrNoRemote
	}
	wait, code := native.Deadline(ms)
	if err := s.result("session time", code); err != nil {
		return 0, err
	}
	for i := range p {
		if len(s.decoder.prefix) != 0 {
			p[i] = s.decoder.takeByte().Byte
			s.decoder.afterCR[RemoteInput] = false
			wait = native.Wait{}
			continue
		}
		sample, ok, err := s.sample(wait, true)
		if err != nil {
			return i, err
		}
		if !ok {
			if i > 0 {
				return i, nil
			}
			return 0, ErrTimeout
		}
		if !sample.Remote || sample.Extended {
			s.decoder.replay = &sample
			if i > 0 {
				return i, nil
			}
			return 0, ErrUnsupported
		}
		s.decoder.afterCR[RemoteInput] = false
		p[i] = sample.Byte
		wait = native.Wait{}
	}
	return len(p), nil
}

// WriteRaw sends counted bytes without display conversion. Telnet framing
// still applies. On timeout, resume with p[n:] before sending other data.
// Keep CR and LF in the same block for NVT connections.
// See [WaitForever] for timeout limits.
func (d *Door) WriteRaw(p []byte, timeout time.Duration) (int, error) {
	if len(p) > math.MaxInt32 {
		return 0, ErrInvalidParameter
	}
	ms, err := waitMillis(timeout)
	if err != nil {
		return 0, err
	}
	s, err := d.enter()
	if err != nil {
		return 0, err
	}
	defer s.mu.Unlock()
	if native.Local() {
		return 0, ErrNoRemote
	}
	n, timeoutReached, code := native.Send(p, ms)
	if err := s.result("send", code); err != nil {
		return n, err
	}
	if timeoutReached {
		return n, ErrTimeout
	}
	return n, nil
}

// TelnetStatus is a snapshot of effective BINARY directions. Input can
// change both directions when the peer supplies a STATUS response.
type TelnetStatus struct {
	Mode     TelnetBinary
	Reported bool
}

// TelnetBinary reports false and nil for a non-Telnet transport.
func (d *Door) TelnetBinary() (TelnetStatus, bool, error) {
	s, err := d.enter()
	if err != nil {
		return TelnetStatus{}, false, err
	}
	defer s.mu.Unlock()
	rx, tx, reported, code := native.Telnet()
	if code == native.Unsupported {
		return TelnetStatus{}, false, nil
	}
	if err := s.result("telnet status", code); err != nil {
		return TelnetStatus{}, false, err
	}
	mode := BinaryNone
	switch {
	case rx && tx:
		mode = BinaryBoth
	case rx:
		mode = BinaryReceive
	case tx:
		mode = BinaryTransmit
	}
	return TelnetStatus{Mode: mode, Reported: reported}, true, nil
}

func (d *Door) unsolicited(enable, restoring bool) (bool, error) {
	s, err := d.enter()
	// There is nothing to restore after shutdown. An exit triggered
	// by restoration itself still needs to reach the caller.
	if restoring && err == ErrSessionEnded {
		return false, nil
	}
	if err != nil {
		return false, err
	}
	defer s.mu.Unlock()
	prev, code := native.Unsolicited(enable)
	return prev, s.result("unsolicited output", code)
}

// WithUnsolicitedOutputDisabled defers kernel output during an exchange.
// Include retries inside work. Restoring the previous setting may dispatch
// deferred warnings or terminate the session. Nested calls are supported.
// If work ends the session, restoration is skipped.
func (d *Door) WithUnsolicitedOutputDisabled(work func() error) (err error) {
	if work == nil {
		return ErrInvalidParameter
	}
	prev, err := d.unsolicited(false, false)
	if err != nil {
		return err
	}
	defer func() {
		if _, restore := d.unsolicited(prev, true); restore != nil {
			err = errors.Join(err, restore)
		}
	}()
	return work()
}

// RawStream adapts the remote stream to io.Reader and io.Writer. Use it
// only on the owning goroutine. Deadlines apply to subsequent calls.
// A zero time clears a deadline. Deadlines more than 4,294,967,294
// milliseconds in the future return [ErrInvalidParameter] and leave
// the previous deadlines unchanged.
type RawStream struct {
	door        *Door
	read, write time.Time
}

// RawStream creates an adapter with no deadlines.
func (d *Door) RawStream() *RawStream { return &RawStream{door: d} }

// SetDeadline changes both deadlines. A zero time clears them.
func (r *RawStream) SetDeadline(t time.Time) error {
	if err := r.SetReadDeadline(t); err != nil {
		return err
	}
	r.write = t
	return nil
}

// SetReadDeadline changes the absolute read deadline.
func (r *RawStream) SetReadDeadline(t time.Time) error {
	if time.Until(t) > maxWait {
		return ErrInvalidParameter
	}
	r.read = t
	return nil
}

// SetWriteDeadline changes the absolute write deadline.
func (r *RawStream) SetWriteDeadline(t time.Time) error {
	if time.Until(t) > maxWait {
		return ErrInvalidParameter
	}
	r.write = t
	return nil
}

func remaining(end time.Time) (time.Duration, error) {
	if end.IsZero() {
		return WaitForever, nil
	}
	left := time.Until(end)
	if left <= 0 {
		return 0, ErrTimeout
	}
	return left, nil
}

// Read waits for the first byte until the read deadline.
func (r *RawStream) Read(p []byte) (int, error) {
	wait, err := remaining(r.read)
	if err != nil {
		return 0, err
	}
	return r.door.ReadRaw(p, wait)
}

// Write sends until completion or the write deadline.
func (r *RawStream) Write(p []byte) (int, error) {
	wait, err := remaining(r.write)
	if err != nil {
		return 0, err
	}
	return r.door.WriteRaw(p, wait)
}
