package opendoors

import (
	"errors"
	"strings"
	"time"
	"unicode"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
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
	if err := s.lock(); err != nil {
		return nil, err
	}
	defer s.mu.Unlock()
	if s.returned.Load() {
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
// Flush and close protected files inside work. Door calls may run during work,
// but a second ticket returns ErrBusy. Session shutdown releases the ticket.
// Timeout bounds the wait, excluding filesystem delays.
// See [WaitForever] for timeout limits.
func (d *Door) WithReservation(name string, timeout time.Duration, work func() error) (err error) {
	if work == nil {
		return ErrInvalidParameter
	}
	if _, err := waitMillis(timeout); err != nil {
		return err
	}
	ticket, err := d.RequestReservation(name)
	if err != nil {
		return err
	}
	defer func() {
		// Shutdown already releases any outstanding ticket.
		if cleanup := ticket.Close(); cleanup != nil && !errors.Is(cleanup, ErrSessionEnded) {
			err = errors.Join(err, cleanup)
		}
	}()
	acquired, err := ticket.Wait(timeout)
	if err != nil {
		return err
	}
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

// CanPage checks the current operator paging schedule without prompting.
// PageSysop checks again after reading a reason.
func (d *Door) CanPage() (bool, error) {
	s, err := d.enter()
	if err != nil {
		return false, err
	}
	defer s.mu.Unlock()
	return native.CanPage(), nil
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
