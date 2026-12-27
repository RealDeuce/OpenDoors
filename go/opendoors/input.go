package opendoors

import (
	"time"
	"unicode"
	"unicode/utf8"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// KeyCode distinguishes characters (including control characters) from special keys.
type KeyCode uint8

const (
	KeyRune KeyCode = iota
	KeyUp
	KeyDown
	KeyLeft
	KeyRight
	KeyHome
	KeyEnd
	KeyPageUp
	KeyPageDown
	KeyInsert
	KeyDelete
	KeyShiftTab
	KeyF1
	KeyF2
	KeyF3
	KeyF4
	KeyF5
	KeyF6
	KeyF7
	KeyF8
	KeyF9
	KeyF10
	KeyF11
	KeyF12
	KeyExtended
)

// Key contains a Rune for KeyRune, or the original scan byte for KeyExtended.
type Key struct {
	Code KeyCode
	Rune rune
	Scan byte
}

// InputSource identifies the keyboard or caller that supplied an event.
type InputSource uint8

const (
	LocalInput InputSource = iota
	RemoteInput
)

// Event preserves the origin of a decoded key.
type Event struct {
	Key    Key
	Source InputSource
}

var extendedKeys = map[byte]KeyCode{
	native.Up: KeyUp, native.Down: KeyDown, native.Left: KeyLeft, native.Right: KeyRight,
	native.Home: KeyHome, native.End: KeyEnd, native.PageUp: KeyPageUp, native.PageDown: KeyPageDown,
	native.Insert: KeyInsert, native.Delete: KeyDelete, native.ShiftTab: KeyShiftTab,
	native.F11: KeyF11, native.F12: KeyF12,
}

func extended(code byte) Key {
	if code >= native.F1 && code <= native.F10 {
		return Key{Code: KeyF1 + KeyCode(code-native.F1)}
	}
	if named, ok := extendedKeys[code]; ok {
		return Key{Code: named}
	}
	return Key{Code: KeyExtended, Scan: code}
}

type decoder struct {
	prefix []byte
	replay *native.Sample
	// ReadLine returns at CR without waiting for an optional LF. The
	// keyboard and the remote caller have independent input streams.
	afterCR [RemoteInput + 1]bool
}

func (dec *decoder) takeByte() native.Sample {
	b := dec.prefix[0]
	dec.prefix = dec.prefix[1:]
	return native.Sample{Byte: b, Remote: true}
}

// A byte read may have taken the lead byte from a buffered character.
func (dec *decoder) orphaned() bool {
	return len(dec.prefix) > 0 && dec.prefix[0] < 0xc2
}

func (dec *decoder) accept(sample native.Sample, utf, local bool, policy EncodingErrors) (Event, bool, error) {
	var ev Event
	if sample.Remote && !local {
		ev.Source = RemoteInput
	}
	if dec.afterCR[ev.Source] {
		dec.afterCR[ev.Source] = false
		if !sample.Extended && sample.Byte == '\n' {
			return Event{}, false, nil
		}
	}
	switch {
	case sample.Extended && (!sample.Remote || len(dec.prefix) == 0):
		ev.Key = extended(sample.Byte)
	case !sample.Remote || !utf:
		ev.Key.Rune = character(sample.Byte)
	default:
		// Local keys can interrupt a remote UTF-8 sequence without completing it.
		// Keep the first non-continuation for the next read, even a scan code.
		if !sample.Extended {
			dec.prefix = append(dec.prefix, sample.Byte)
			if !utf8.FullRune(dec.prefix) {
				return Event{}, false, nil
			}
			r, n := utf8.DecodeRune(dec.prefix)
			if r != utf8.RuneError || n > 1 {
				dec.prefix = dec.prefix[:0]
				ev.Key.Rune = r
				return ev, true, nil
			}
		}
		if sample.Extended || len(dec.prefix) > 1 {
			dec.replay = &sample
		}
		dec.prefix = dec.prefix[:0]
		if policy == Strict {
			return Event{}, false, ErrEncoding
		}
		ev.Key.Rune = utf8.RuneError
	}
	return ev, true, nil
}

const maxWait = (native.Forever - 1) * time.Millisecond

func milliseconds(d time.Duration) (uint32, error) {
	if d < 0 || d > maxWait {
		return 0, ErrInvalidParameter
	}
	return uint32((d + time.Millisecond - 1) / time.Millisecond), nil
}

func (s *session) sample(wait native.Wait, raw bool) (native.Sample, bool, error) {
	sample, ok, code := native.Input(wait, raw)
	if err := s.result("input", code); err != nil {
		return native.Sample{}, false, err
	}
	if !ok {
		conn, err := s.connection()
		if err != nil {
			return native.Sample{}, false, err
		}
		if conn == Disconnected {
			disabled, _ := native.Lookup("od_disable")
			if DisableFlags(disabled.Number())&DisableCarrierDetection != 0 {
				return native.Sample{}, false, ErrDisconnected
			}
			// The kernel defers shutdown while the decoder still holds
			// a final sequence. An empty poll can race with socket EOF.
			return native.Sample{}, false, s.result("poll", native.Poll())
		}
	}
	return sample, ok, nil
}

func (s *session) read(ms uint32) (Event, bool, error) {
	wait, code := native.Deadline(ms)
	if err := s.result("session time", code); err != nil {
		return Event{}, false, err
	}
	return s.readUntil(wait)
}

func (s *session) readUntil(wait native.Wait) (Event, bool, error) {
	_, _, _, _, utf := native.Terminal()
	local := native.Local()
	if s.pendingCharacter() {
		expired, code := wait.Expired()
		if err := s.result("session time", code); err != nil || expired {
			return Event{}, false, err
		}
	}
	if s.decoder.orphaned() {
		s.decoder.takeByte()
		if s.policy == Strict {
			return Event{}, false, ErrEncoding
		}
		ev := Event{Key: Key{Rune: utf8.RuneError}}
		if !local {
			ev.Source = RemoteInput
		}
		return ev, true, nil
	}
	for {
		var sample native.Sample
		if s.decoder.replay != nil {
			sample = *s.decoder.replay
			s.decoder.replay = nil
			native.SetInputPending(false)
		} else {
			next, ok, err := s.sample(wait, false)
			if err != nil || !ok {
				return Event{}, false, err
			}
			sample = next
		}
		if event, ok, err := s.decoder.accept(sample, utf, local, s.policy); ok || err != nil {
			if s.decoder.replay != nil {
				native.SetInputPending(true)
			}
			if wait.Arrival != nil {
				*wait.Arrival = sample.Arrival
			}
			return event, ok, err
		}
	}
}

func (s *session) readEvent() (Event, error) {
	for {
		event, ok, err := s.read(native.Forever)
		if err != nil || ok {
			return event, err
		}
	}
}

// ReadEvent waits for a complete input event and services the kernel.
func (d *Door) ReadEvent() (Event, error) {
	s, err := d.enter()
	if err != nil {
		return Event{}, err
	}
	defer s.mu.Unlock()
	return s.readEvent()
}

// ReadKey waits for a decoded key and discards its source.
func (d *Door) ReadKey() (Key, error) {
	e, err := d.ReadEvent()
	return e.Key, err
}

// ReadEventTimeout waits up to timeout, rounded up to milliseconds. Expiry
// returns false and nil. A partial character survives the timeout.
// The timeout must be between zero and 4,294,967,294 milliseconds.
func (d *Door) ReadEventTimeout(timeout time.Duration) (Event, bool, error) {
	ms, err := milliseconds(timeout)
	if err != nil {
		return Event{}, false, err
	}
	s, err := d.enter()
	if err != nil {
		return Event{}, false, err
	}
	defer s.mu.Unlock()
	return s.read(ms)
}

// TimedInput pairs a decoded event with its arrival on the session clock.
type TimedInput struct {
	Event   Event
	Arrival time.Duration
}

// PollInput translates queued bytes without waiting for a continuation.
// A split escape sequence or UTF-8 character survives to the next poll.
func (d *Door) PollInput() (TimedInput, bool, error) {
	s, err := d.enter()
	if err != nil {
		return TimedInput{}, false, err
	}
	defer s.mu.Unlock()
	var ms uint64
	e, ok, err := s.readUntil(native.Wait{Arrival: &ms})
	return TimedInput{e, time.Duration(ms) * time.Millisecond}, ok, err
}

// PollEvent checks for queued input. V6 can wait up to 250 ms between
// bytes when translating a partial escape sequence during a zero wait.
func (d *Door) PollEvent() (Event, bool, error) { return d.ReadEventTimeout(0) }

// KeyPending checks for queued input without consuming it. A pending
// byte need not be a complete character.
func (d *Door) KeyPending() (bool, error) {
	s, err := d.enter()
	if err != nil {
		return false, err
	}
	defer s.mu.Unlock()
	pending, code := native.Pending()
	return pending || s.decoder.replay != nil, s.result("key pending", code)
}

// ClearInput discards type-ahead and any pending decoded input.
func (d *Door) ClearInput() error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	if err := s.result("clear input", native.ClearInput()); err != nil {
		return err
	}
	s.decoder = decoder{}
	native.SetInputPending(false)
	return nil
}

// ReadLine echoes and edits a line. Capacity is 1 to 65534 bytes in the
// connection encoding, excluding the CR, LF or CRLF terminator. CR completes
// the line immediately. The next decoded read skips a paired LF.
//
// Echo uses CP437 cells even on UTF-8 connections. A character outside CP437
// ends the read with [ErrEncoding] in strict mode. In replacement mode it
// echoes as '?' and the returned string retains the original character.
func (d *Door) ReadLine(capacity int) (string, error) {
	if capacity < 1 || capacity > 65534 {
		return "", ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return "", err
	}
	defer s.mu.Unlock()
	_, _, _, _, utf := native.Terminal()
	width := func(r rune) int {
		if utf {
			return utf8.RuneLen(r)
		}
		return 1
	}
	var line []rune
	used := 0
	for {
		event, err := s.readEvent()
		if err != nil {
			return "", err
		}
		k := event.Key
		r := k.Rune
		switch {
		case k.Code == KeyRune && (r == '\r' || r == '\n'):
			s.decoder.afterCR[event.Source] = r == '\r'
			return string(line), s.text("\n", false)
		case k.Code == KeyDelete || k.Code == KeyRune && (r == '\b' || r == 127):
			if n := len(line); n > 0 {
				used -= width(line[n-1])
				line = line[:n-1]
				if err := s.text("\b \b", false); err != nil {
					return "", err
				}
			}
		case k.Code == KeyRune && !unicode.IsControl(r) && used+width(r) <= capacity:
			if err := s.text(string(r), false); err != nil {
				return "", err
			}
			line = append(line, r)
			used += width(r)
		}
	}
}

// Answer waits without echo for a printable ASCII choice, ignoring ASCII
// case. The returned letter uses the spelling in choices.
func (d *Door) Answer(choices string) (rune, error) {
	if !printable(choices) {
		return 0, ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return 0, err
	}
	defer s.mu.Unlock()
	for {
		ev, err := s.readEvent()
		if err != nil {
			return 0, err
		}
		if ev.Key.Code == KeyRune && ev.Key.Rune < 128 {
			for _, r := range choices {
				if unicode.ToUpper(r) == unicode.ToUpper(ev.Key.Rune) {
					return r, nil
				}
			}
		}
	}
}

// ResetInactivity restarts the caller's idle timer.
func (d *Door) ResetInactivity() error { return d.command("reset inactivity", native.ResetInactivity) }

// Sleep yields cooperatively and polls at least once, even at zero.
// The duration must be between zero and 4,294,967,294 milliseconds.
func (d *Door) Sleep(duration time.Duration) error {
	ms, err := milliseconds(duration)
	if err != nil {
		return err
	}
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	end := time.Now().Add(time.Duration(ms) * time.Millisecond)
	for {
		if err := s.result("sleep", native.Sleep(min(ms, 50))); err != nil {
			return err
		}
		if err := s.result("poll", native.Poll()); err != nil {
			return err
		}
		remaining := time.Until(end)
		if remaining <= 0 {
			return nil
		}
		ms, _ = milliseconds(remaining)
	}
}
