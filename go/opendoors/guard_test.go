package opendoors

import (
	"errors"
	"strings"
	"testing"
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
	err := failure("initialize", 8, ErrInitialization)
	var op *OpError
	if !errors.As(err, &op) || !errors.Is(err, ErrInitialization) ||
		op.NativeCode != 8 || !strings.Contains(err.Error(), "initialize") ||
		!strings.Contains(err.Error(), "8") {
		t.Fatal(err)
	}
}
