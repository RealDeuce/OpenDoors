package opendoors

import (
	"os"
	"runtime"
	"strings"
	"sync"
	"syscall"
	"time"
	"unicode/utf8"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// LockMode selects reader or writer admission for [LockFile].
type LockMode uint8

const (
	ExclusiveLock LockMode = iota
	SharedLock
)

// LockStrategy chooses a file locking convention. Use the same strategy in all processes.
type LockStrategy uint8

const (
	// PortableLock uses the original OpenDoors byte ranges.
	PortableLock LockStrategy = iota
	// NativeLock uses flock on Unix or a shared or exclusive first byte on Windows.
	NativeLock
)

type lockFailure struct{ syscall.Errno }

func (e lockFailure) Is(target error) bool { return target == ErrNative || e.Errno.Is(target) }
func (e lockFailure) Unwrap() error        { return e.Errno }

// FileLock owns one acquisition until Close, even across session shutdown.
type FileLock struct{ state *fileLockState }

type fileLockState struct {
	mu     sync.Mutex
	ticket native.FileTicket
}

// TryLockFile polls once using portable locks. Only contention returns nil, false, nil.
func TryLockFile(path string, mode LockMode) (*FileLock, bool, error) {
	return TryLockFileWith(path, mode, PortableLock)
}

// TryLockFileWith polls once using the selected convention. An acquired lock
// must be closed. Filesystem errors retain the path and operation.
func TryLockFileWith(path string, mode LockMode, strategy LockStrategy) (*FileLock, bool, error) {
	lock, err := LockFileWith(path, mode, 0, strategy)
	if err == ErrTimeout {
		return nil, false, nil
	}
	return lock, err == nil, err
}

// LockFile locks a dedicated, persistent lock file. All participants must use
// the same path. Zero polls, WaitForever waits indefinitely, and a timed-out
// attempt returns ErrTimeout. This never starts or services a door session.
func LockFile(path string, mode LockMode, timeout time.Duration) (*FileLock, error) {
	return LockFileWith(path, mode, timeout, PortableLock)
}

// LockFileWith accepts native paths. Acquisition failures with OS diagnostics
// return an *os.PathError matching ErrNative and the underlying system error.
func LockFileWith(path string, mode LockMode, timeout time.Duration, strategy LockStrategy) (*FileLock, error) {
	if path == "" || strings.IndexByte(path, 0) >= 0 || (strategy != PortableLock && strategy != NativeLock) {
		return nil, ErrInvalidParameter
	}
	if runtime.GOOS == "windows" && !utf8.ValidString(path) {
		return nil, ErrEncoding
	}
	if mode != ExclusiveLock && mode != SharedLock {
		return nil, ErrInvalidParameter
	}
	ms, err := waitMillis(timeout)
	if err != nil {
		return nil, err
	}
	ticket, pending, op, code := native.LockFile(path, mode == SharedLock, ms, strategy == NativeLock)
	if pending {
		return nil, ErrTimeout
	}
	if !ticket.Valid() {
		if code != 0 {
			return nil, &os.PathError{Op: op, Path: path, Err: lockFailure{syscall.Errno(code)}}
		}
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
