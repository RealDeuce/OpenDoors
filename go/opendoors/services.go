package opendoors

import (
	"errors"
	"strings"
	"time"
	"unicode"

	"github.com/RealDeuce/OpenDoors/go/opendoors/internal/native"
)

// NotificationKind describes an observation made during native processing.
type NotificationKind uint8

const (
	ChatStarted NotificationKind = iota
	ChatEnded
	TimeMessage
	CarrierLost
	SessionEnding
	Overflow
)

// Notification includes a Message for TimeMessage and a Dropped count for Overflow.
type Notification struct {
	Kind    NotificationKind
	Message string
	Dropped uint32
}

// DrainNotifications returns the oldest 32 observations in order, followed by
// any overflow count. It is usable after native shutdown until Run returns.
// Setting Config.Notifications makes the door responsible for showing warnings.
func (d *Door) DrainNotifications() ([]Notification, error) {
	if d == nil || d.state == nil {
		return nil, ErrSessionEnded
	}
	s := d.state
	if !s.mu.TryLock() {
		return nil, ErrBusy
	}
	defer s.mu.Unlock()
	if s.returned {
		return nil, ErrSessionEnded
	}
	batch, dropped := native.Drain()
	out := make([]Notification, 0, len(batch)+1)
	for _, notice := range batch {
		var event Notification
		switch notice.Kind {
		case native.ChatStart:
			event.Kind = ChatStarted
		case native.ChatEnd:
			event.Kind = ChatEnded
		case native.TimeMessage:
			event.Kind = TimeMessage
			event.Message = decode437(notice.Message)
		case native.Lost:
			event.Kind = CarrierLost
		case native.Ending:
			event.Kind = SessionEnding
		}
		out = append(out, event)
	}
	if dropped != 0 {
		out = append(out, Notification{Kind: Overflow, Dropped: dropped})
	}
	return out, nil
}

func printable(s string) bool {
	if s == "" {
		return false
	}
	for _, r := range s {
		if r < 32 || r > 126 {
			return false
		}
	}
	return true
}

// WithReservation holds one named ticket in Config.Registry while work runs.
// Flush and close protected files inside work. Door calls are unavailable
// while holding a ticket. Timeout bounds the wait, excluding filesystem delays.
// See [WaitForever] for timeout limits.
func (d *Door) WithReservation(name string, timeout time.Duration, work func() error) (err error) {
	if work == nil || len(name) > 31 || !printable(name) {
		return ErrInvalidParameter
	}
	ms, err := waitMillis(timeout)
	if err != nil {
		return err
	}
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	if s.ticket != nil {
		return ErrBusy
	}
	wait, code := native.Deadline(ms)
	if err := s.result("session time", code); err != nil {
		return err
	}
	if err := s.result("request reservation", native.Request(name)); err != nil {
		return err
	}
	acquired, code := native.Acquire(wait)
	// A native wait failure detaches the registry. A timeout leaves a
	// pending ticket that still requires cancellation.
	if err := s.result("acquire reservation", code); err != nil {
		return err
	}
	defer func() {
		if cleanup := s.result("release reservation", native.Release()); cleanup != nil {
			err = errors.Join(err, cleanup)
		}
	}()
	if !acquired {
		return ErrTimeout
	}
	return work()
}

// Log appends and flushes one line to Config.LogFile.
func (d *Door) Log(message string) error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	if !s.logging {
		return ErrUnsupported
	}
	if strings.IndexFunc(message, unicode.IsControl) >= 0 {
		return ErrInvalidParameter
	}
	encoded, err := encode437(message, s.policy)
	if err != nil {
		return err
	}
	return s.result("log", native.Log(encoded))
}

func (s *session) pendingCharacter() bool {
	return len(s.decoder.prefix) > 0 || s.decoder.replay != nil
}

// Menu displays a native hotkey file. A missing file returns false and nil
// so the caller can draw its own fallback menu.
func (d *Door) Menu(path, choices string) (rune, bool, error) {
	if !printable(choices) {
		return 0, false, ErrInvalidParameter
	}
	if err := validatePath(path); err != nil {
		return 0, false, err
	}
	s, err := d.enter()
	if err != nil {
		return 0, false, err
	}
	defer s.mu.Unlock()
	if s.pendingCharacter() {
		return 0, false, ErrUnsupported
	}
	key, code := native.Menu(path, choices, true)
	if err := s.result("menu", code); err != nil {
		return 0, false, err
	}
	if key != 0 {
		clear(s.decoder.afterCR[:])
	}
	return rune(key), key != 0, nil
}

// PageSysop asks for a reason and pages the operator. Enter cancels.
func (d *Door) PageSysop() error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	if s.pendingCharacter() {
		return ErrUnsupported
	}
	clear(s.decoder.afterCR[:])
	return s.result("page sysop", native.Page())
}
