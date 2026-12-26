package opendoors

import (
	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
	"sync"
)

// LocalTerminal owns a console independently of a door session.
// Copies share the same lifetime. Close it before starting the door.
type LocalTerminal struct{ state *editorState }

type editorState struct {
	mu     sync.Mutex
	handle native.Editor
}

// OpenLocalTerminal acquires the controlling terminal without changing stdio.
func OpenLocalTerminal() (*LocalTerminal, error) {
	if !claimed.CompareAndSwap(false, true) {
		return nil, ErrAlreadyInitialized
	}
	handle := native.OpenEditor()
	if !handle.Valid() {
		claimed.Store(false)
		return nil, ErrUnsupported
	}
	return &LocalTerminal{&editorState{handle: handle}}, nil
}

// Close attempts restoration once. An error reports incomplete cleanup.
func (t *LocalTerminal) Close() error {
	if t == nil || t.state == nil {
		return nil
	}
	s := t.state
	s.mu.Lock()
	defer s.mu.Unlock()
	if !s.handle.Valid() {
		return nil
	}
	ok := s.handle.Close()
	s.handle = native.Editor{}
	claimed.Store(false)
	if !ok {
		return ErrNative
	}
	return nil
}

// Size measures the current viewport in columns and rows.
func (t *LocalTerminal) Size() (int, int, error) {
	if t == nil || t.state == nil {
		return 0, 0, ErrInvalidParameter
	}
	s := t.state
	s.mu.Lock()
	defer s.mu.Unlock()
	w, h, ok := s.handle.Size()
	if !ok {
		return 0, 0, ErrNative
	}
	return w, h, nil
}

// Poll returns one decoded key and a ready flag without waiting for a suffix.
func (t *LocalTerminal) Poll() (Key, bool, error) {
	if t == nil || t.state == nil {
		return Key{}, false, ErrInvalidParameter
	}
	s := t.state
	s.mu.Lock()
	defer s.mu.Unlock()
	code, scan, status := s.handle.Poll()
	if status < 0 {
		return Key{}, false, ErrNative
	}
	if status == 0 {
		return Key{}, false, nil
	}
	if scan {
		return extended(byte(code)), true, nil
	}
	return Key{Code: KeyRune, Rune: code}, true, nil
}
