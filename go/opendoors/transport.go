package opendoors

import (
	"math"
	"os"
	"sync"
	"time"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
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
	return s.readRaw(p, ms)
}

func (s *session) readRaw(p []byte, ms uint32) (int, error) {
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
			native.SetInputPending(true)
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
	return s.writeRaw(p, ms)
}

func (s *session) writeRaw(p []byte, ms uint32) (int, error) {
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

func (s *session) unsolicited(enable bool) (bool, error) {
	prev, code := native.Unsolicited(enable)
	return prev, s.result("unsolicited output", code)
}

// WithUnsolicitedOutputDisabled defers kernel output during an exchange.
// Include retries inside work. Restoring the previous setting may dispatch
// deferred warnings or terminate the session. Nested calls are supported.
// Overlapping scopes restore in reverse order of entry. If work ends
// the session, restoration is skipped.
func (d *Door) WithUnsolicitedOutputDisabled(work func() error) (err error) {
	if work == nil {
		return ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	prev, err := s.unsolicited(false)
	if err != nil {
		return err
	}
	return s.withScope(&s.suppression, work, func() error {
		if s.ended {
			return nil
		}
		_, err := s.unsolicited(prev)
		return err
	})
}

// RawStream adapts the remote stream to io.Reader and io.Writer. Share the
// pointer between goroutines. Deadlines are checked when a call gets the
// session lock. Changing a deadline does not interrupt active native I/O.
// A zero time clears a deadline. Deadlines more than 4,294,967,294
// milliseconds in the future return [ErrInvalidParameter] and leave
// the previous deadlines unchanged.
type RawStream struct {
	door        *Door
	mu          sync.Mutex
	read, write time.Time
}

// RawStream creates an adapter with no deadlines.
func (d *Door) RawStream() *RawStream { return &RawStream{door: d} }

// SetDeadline changes both deadlines. A zero time clears them.
func (r *RawStream) SetDeadline(t time.Time) error {
	if time.Until(t) > maxWait {
		return ErrInvalidParameter
	}
	r.mu.Lock()
	defer r.mu.Unlock()
	r.read, r.write = t, t
	return nil
}

// SetReadDeadline changes the absolute read deadline.
func (r *RawStream) SetReadDeadline(t time.Time) error {
	if time.Until(t) > maxWait {
		return ErrInvalidParameter
	}
	r.mu.Lock()
	defer r.mu.Unlock()
	r.read = t
	return nil
}

// SetWriteDeadline changes the absolute write deadline.
func (r *RawStream) SetWriteDeadline(t time.Time) error {
	if time.Until(t) > maxWait {
		return ErrInvalidParameter
	}
	r.mu.Lock()
	defer r.mu.Unlock()
	r.write = t
	return nil
}

func (r *RawStream) wait(deadline *time.Time) (uint32, error) {
	r.mu.Lock()
	end := *deadline
	r.mu.Unlock()
	if end.IsZero() {
		return native.Forever, nil
	}
	left := time.Until(end)
	if left <= 0 {
		return 0, ErrTimeout
	}
	return milliseconds(left)
}

// Read waits for the first byte until the read deadline.
func (r *RawStream) Read(p []byte) (int, error) {
	s, err := r.door.enter()
	if err != nil {
		return 0, err
	}
	defer s.mu.Unlock()
	wait, err := r.wait(&r.read)
	if err != nil {
		return 0, err
	}
	return s.readRaw(p, wait)
}

// Write sends until completion or the write deadline.
func (r *RawStream) Write(p []byte) (int, error) {
	if len(p) > math.MaxInt32 {
		return 0, ErrInvalidParameter
	}
	s, err := r.door.enter()
	if err != nil {
		return 0, err
	}
	defer s.mu.Unlock()
	wait, err := r.wait(&r.write)
	if err != nil {
		return 0, err
	}
	return s.writeRaw(p, wait)
}
