package opendoors

import (
	"sync"
	"time"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// LockMode selects reader or writer admission for [LockFile].
type LockMode uint8

const (
	ExclusiveLock LockMode = iota
	SharedLock
)

// FileLock owns one acquisition until Close, even across session shutdown.
type FileLock struct{ state *fileLockState }

type fileLockState struct {
	mu     sync.Mutex
	ticket native.FileTicket
}

// LockFile locks a dedicated, persistent lock file. All participants must use
// the same path. Zero polls, WaitForever waits indefinitely, and a timed-out
// attempt returns ErrTimeout. This never starts or services a door session.
func LockFile(path string, mode LockMode, timeout time.Duration) (*FileLock, error) {
	if err := validatePath(path); err != nil {
		return nil, err
	}
	if mode != ExclusiveLock && mode != SharedLock {
		return nil, ErrInvalidParameter
	}
	ms, err := waitMillis(timeout)
	if err != nil {
		return nil, err
	}
	ticket, pending := native.LockFile(path, mode == SharedLock, ms)
	if pending {
		return nil, ErrTimeout
	}
	if !ticket.Valid() {
		return nil, ErrNative
	}
	return &FileLock{state: &fileLockState{ticket: ticket}}, nil
}

// Close releases one acquisition. Subsequent calls have no effect.
func (l *FileLock) Close() error {
	if l == nil || l.state == nil {
		return nil
	}
	s := l.state
	s.mu.Lock()
	defer s.mu.Unlock()
	if s.ticket.Valid() {
		ok := s.ticket.Release()
		s.ticket = native.FileTicket{}
		if !ok {
			return ErrNative
		}
	}
	return nil
}
