package opendoors

import (
	"errors"
	"strings"
	"testing"

	"github.com/RealDeuce/OpenDoors/go/opendoors/internal/native"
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
	defer s.mu.Unlock()
	if !errors.Is(d.Poll(), ErrBusy) || !errors.Is(d.Hangup(), ErrBusy) {
		t.Fatal("overlapping call accepted")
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
