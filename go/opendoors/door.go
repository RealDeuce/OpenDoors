// Package opendoors runs one synchronous BBS door session per process.
//
// Start with [Config.Run]. Only its callback goroutine may use the [Door].
// Save caller information with [Door.User], [Door.System] and [Door.Terminal].
// Their snapshots outlive the session. Return from the callback to release
// the session and report errors to the launcher.
//
// Display methods take Go text and convert it to CP437 screen cells. For
// a binary protocol use [Door.RawStream] inside [Door.WithUnsolicitedOutputDisabled].
// During long computations call [Door.Poll] to service the cooperative kernel.
//
// Builds require cgo. By default the package compiles the bundled console
// library. The opendoors_system build tag selects a matching shared SDK
// through pkg-config.
package opendoors

import (
	"errors"
	"runtime"
	"sync"
	"sync/atomic"

	"github.com/RealDeuce/OpenDoors/go/opendoors/internal/native"
)

// Door is valid only on the goroutine executing the Run callback.
// Copies refer to the same session and expire together.
type Door struct {
	state *session
}

type session struct {
	mu                sync.Mutex
	ended             bool
	returned, logging bool
	policy            EncodingErrors
	decoder           decoder
	ticket            *Door
	popups            [11]bool
}

var claimed atomic.Bool

// Run claims the only native initialization attempt in this process.
// Validation errors leave the attempt available. Setup failures after the
// claim and before fn starts match [ErrInitialization] and their cause.
// It returns to the BBS on success, error or panic, unless the caller has
// already hung up. Some fatal V6 startup failures can terminate the process.
func (cfg Config) Run(fn func(*Door) error) error {
	return cfg.RunWith(Setup{}, fn)
}

// RunWith starts a session like [Config.Run] with additional launcher settings
// and hooks. Both cfg and options are validated before claiming the process.
func (cfg Config) RunWith(options Setup, fn func(*Door) error) (err error) {
	if fn == nil {
		return ErrInvalidParameter
	}
	setup, err := cfg.prepare()
	if err != nil {
		return err
	}
	if err := options.Validate(); err != nil {
		return err
	}
	if !claimed.CompareAndSwap(false, true) {
		return ErrAlreadyInitialized
	}
	runtime.LockOSThread()
	defer runtime.UnlockOSThread()
	defer native.ReleaseSettings()
	defer native.CheckHooks()
	if code := native.Prepare(setup); code != 0 {
		return initializationError(failure("prepare", code))
	}
	if err := options.apply(cfg.EncodingErrors); err != nil {
		return initializationError(err)
	}
	if code := native.Start(); code != 0 {
		return initializationError(failure("initialize", code))
	}
	s := &session{policy: cfg.EncodingErrors, logging: cfg.LogFile != "" || options.EnableLog}
	defer func() {
		s.mu.Lock()
		defer s.mu.Unlock()
		s.returned = true
		if !s.ended {
			if cleanup := s.close(0, false); cleanup != nil {
				err = errors.Join(err, cleanup)
			}
		}
	}()
	d := &Door{state: s}
	if cfg.Inactivity != nil {
		if err := d.SetInactivity(*cfg.Inactivity); err != nil {
			return initializationError(err)
		}
	}
	if s.logging {
		if err := s.result("open log", native.OpenLog()); err != nil {
			return initializationError(err)
		}
	}
	return fn(d)
}

// enter protects against concurrent re-entry as well as expired handles.
// The successful caller must release the lock after the entire operation.
func (d *Door) enter() (*session, error) {
	if d == nil || d.state == nil {
		return nil, ErrSessionEnded
	}
	s := d.state
	if !s.mu.TryLock() {
		return nil, ErrBusy
	}
	if s.ended {
		s.mu.Unlock()
		return nil, ErrSessionEnded
	}
	return s, nil
}

func (s *session) close(level int32, hangup bool) error {
	for i := len(s.popups) - 1; i >= 0; i-- {
		if s.closePopup(i) == native.Ended {
			s.ended = true
			return ErrSessionEnded
		}
	}
	s.ended = true
	return failure("shutdown", native.Close(level, hangup))
}

// Hangup requests disconnection and immediately ends the session.
func (d *Door) Hangup() error { return d.Finish(0, true) }

// Finish ends the session with a native error level. Run still returns to Go.
func (d *Door) Finish(level int32, hangup bool) error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	return s.close(level, hangup)
}

// Poll services the cooperative kernel during computation between I/O calls.
func (d *Door) Poll() error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	return s.result("poll", native.Poll())
}

func (s *session) result(op string, code int) error {
	if code == native.Ended {
		s.ended = true
	}
	return failure(op, code)
}
