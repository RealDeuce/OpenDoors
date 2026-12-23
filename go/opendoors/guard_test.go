package opendoors

import (
	"errors"
	"strings"
	"testing"
	"time"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

func TestEntryGuard(t *testing.T) {
	for _, d := range []*Door{nil, {}} {
		if !errors.Is(d.Poll(), ErrSessionEnded) {
			t.Fatal("uninitialized handle accepted")
		}
	}
	d := &Door{state: new(session)}
	s, err := d.enter()
	if err != nil {
		t.Fatal(err)
	}
	// A queued operation must recheck the session after taking the lock.
	started := make(chan struct{})
	done := make(chan error, 1)
	go func() {
		close(started)
		done <- d.Poll()
	}()
	<-started
	select {
	case err := <-done:
		s.mu.Unlock()
		t.Fatalf("call did not queue: %v", err)
	case <-time.After(25 * time.Millisecond):
	}
	s.ended = true
	s.mu.Unlock()
	if err := <-done; !errors.Is(err, ErrSessionEnded) {
		t.Fatalf("queued call after shutdown: %v", err)
	}
}

func TestDiagnostic(t *testing.T) {
	err := initializationError(failure("initialize", 8))
	var op *OpError
	if !errors.As(err, &op) || !errors.Is(err, ErrInitialization) ||
		op.NativeCode != 8 || !strings.Contains(err.Error(), "initialize") ||
		!strings.Contains(err.Error(), "8") {
		t.Fatal(err)
	}
	for code, want := range map[int]error{native.Parameter: ErrInvalidParameter, native.Ended: ErrSessionEnded} {
		err := initializationError(failure("initialize", code))
		if !errors.Is(err, ErrInitialization) || !errors.Is(err, want) {
			t.Errorf("initialization code %d lost its category or cause: %v", code, err)
		}
	}
}
