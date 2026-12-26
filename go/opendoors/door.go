// Package opendoors runs one synchronous BBS door session per process.
//
// Start with [Config.Run]. Goroutines can share the [Door] until the
// callback returns. Native callbacks cannot reenter the door.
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
	"sync"
	"sync/atomic"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// Door serializes operations across goroutines, including blocking waits.
// Join workers before returning from Run. A queued call cannot interrupt
// another operation or wake a blocked reader.
// Copies refer to the same session and expire together.
type Door struct {
	state *session
}

type session struct {
	mu                   sync.Mutex
	ended                bool
	returned, editing    atomic.Bool
	logging              bool
	windows, suppression []*scope
	policy               EncodingErrors
	decoder              decoder
	ticket               *Door
	popups               [11]bool
}

// The command line splitter uses native state even outside Run. It shares
// the lock with startup, the one session, and shutdown.
var process session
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
// On Unix the binding forwards SIGHUP unless BeforeInit sets DisableSIGHUP.
func (cfg Config) RunWith(options Setup, fn func(*Door) error) error {
	return cfg.runWith(options, fn, nil, nil)
}

func (cfg Config) runWith(options Setup, fn func(*Door) error, overrides *LaunchOverrides, record *native.Record) (err error) {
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
	explicit := overrides != nil && overrides.DropFile != ""
	// Native arguments and callbacks may change the default path or disable companions.
	lateCheck := options.BeforeInit != nil || len(options.Arguments) != 0 || options.GUICommandLine != nil
	if !lateCheck {
		if err := checkCompanions(record, setup.DropFile, explicit); err != nil {
			return err
		}
	}
	if !claimed.CompareAndSwap(false, true) {
		return ErrAlreadyInitialized
	}
	s := &process
	s.mu.Lock()
	defer s.mu.Unlock()
	defer native.ReleaseSettings()
	defer native.CheckHooks()
	if code := native.Prepare(setup); code != 0 {
		return initializationError(failure("prepare", code))
	}
	if err := options.apply(cfg.EncodingErrors); err != nil {
		return initializationError(err)
	}
	if overrides != nil {
		if err := overrides.apply(cfg.EncodingErrors); err != nil {
			return initializationError(err)
		}
	}
	if lateCheck {
		disabled, _ := native.Lookup("od_disable")
		if DisableFlags(disabled.Number())&DisableWildcat == 0 {
			path, _ := native.DropPath()
			if err := checkCompanions(record, path, explicit); err != nil {
				return initializationError(err)
			}
		}
	}
	stopHangup := watchHangup()
	defer stopHangup()
	if code := native.Start(record); code != 0 {
		return initializationError(failure("initialize", code))
	}
	s.policy = cfg.EncodingErrors
	s.logging = cfg.LogFile != "" || options.EnableLog
	s.mu.Unlock()
	defer func() {
		// Reject queued work as soon as the application returns. Wait for
		// the active operation before closing and releasing native state.
		s.returned.Store(true)
		s.mu.Lock()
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
		if err := d.OpenLog(""); err != nil {
			return initializationError(err)
		}
	}
	return fn(d)
}

// Native callbacks cannot wait for the operation that invoked them. An
// application settings edit also runs under the lock and cannot reenter.
func (s *session) lock() error {
	if native.InCallback() || s.editing.Load() {
		return ErrBusy
	}
	s.mu.Lock()
	return nil
}

// enter serializes ordinary operations and rejects expired handles.
// The successful caller must release the lock after the entire operation.
func (d *Door) enter() (*session, error) {
	if d == nil || d.state == nil {
		return nil, ErrSessionEnded
	}
	s := d.state
	if s.returned.Load() {
		return nil, ErrSessionEnded
	}
	if err := s.lock(); err != nil {
		return nil, err
	}
	if s.ended || s.returned.Load() {
		s.mu.Unlock()
		return nil, ErrSessionEnded
	}
	return s, nil
}

// A later window or suppression scope can still be active when an
// earlier callback returns. Restore completed scopes in reverse open order.
type scope struct {
	done    bool
	restore func() error
}

// Called with mu held. Run application work unlocked and return with mu held.
func (s *session) withScope(stack *[]*scope, work, restore func() error) (err error) {
	current := &scope{restore: restore}
	*stack = append(*stack, current)
	s.mu.Unlock()
	defer func() {
		s.mu.Lock()
		current.done = true
		for len(*stack) > 0 {
			i := len(*stack) - 1
			top := (*stack)[i]
			if !top.done {
				break
			}
			(*stack)[i] = nil
			*stack = (*stack)[:i]
			if cleanup := top.restore(); cleanup != nil {
				err = errors.Join(err, cleanup)
			}
		}
	}()
	return work()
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

// ExitReason identifies the cause of shutdown independently of the exit level.
type ExitReason uint8

// Shutdown causes. The Exit* indices into SessionOptions.ExitLevels are separate.
const (
	ReasonExplicit    ExitReason = native.ReasonExplicit
	ReasonCarrierLost ExitReason = native.ReasonCarrierLost
	ReasonHangup      ExitReason = native.ReasonHangup
	ReasonTimeExpired ExitReason = native.ReasonTimeExpired
	ReasonInactivity  ExitReason = native.ReasonInactivity
	ReasonReturnToBBS ExitReason = native.ReasonReturnToBBS
	ReasonDoorLimit   ExitReason = native.ReasonDoorLimit
)

// ExitInfo captures the session just before BeforeExit, after restoring withheld time.
type ExitInfo struct {
	Reason           ExitReason
	ErrorLevel       int32
	Hangup           bool
	MinutesRemaining int16
	ANSI, RIP        bool
}

var savedExit atomic.Pointer[ExitInfo]

// LastExitInfo returns a copy of the process's shutdown snapshot. The second
// result is false until shutdown starts. It is safe inside BeforeExit and
// after Run returns.
func LastExitInfo() (ExitInfo, bool) {
	if info := savedExit.Load(); info != nil {
		return *info, true
	}
	return ExitInfo{}, false
}

// ExitInfo returns the saved snapshot even after ErrSessionEnded.
func (d *Door) ExitInfo() (ExitInfo, bool) {
	if d == nil || d.state == nil {
		return ExitInfo{}, false
	}
	return LastExitInfo()
}

// WritebackIssue classifies the completed drop-file update.
type WritebackIssue int

const (
	WritebackOK    WritebackIssue = native.WritebackOK    // Includes skipped updates.
	WritebackStale WritebackIssue = native.WritebackStale // Missing or changed host file.
	WritebackIO    WritebackIssue = native.WritebackIO    // Other return failure.
)

// WritebackInfo is a copy of the final accounting result.
type WritebackInfo struct {
	Code        int // Same native code as LastWritebackError.
	Issue       WritebackIssue
	Path        string // Affected host path, empty if unavailable.
	SystemError int    // C runtime errno, zero when unavailable.
}

// LastWritebackInfo reports the process-wide result once accounting finishes.
func LastWritebackInfo() (WritebackInfo, bool) {
	code, issue, path, reason := native.WritebackInfo()
	if code < 0 {
		return WritebackInfo{}, false
	}
	return WritebackInfo{code, WritebackIssue(issue), path, reason}, true
}

// WritebackInfo reports the session result even after ErrSessionEnded.
func (d *Door) WritebackInfo() (WritebackInfo, bool) {
	if d == nil || d.state == nil {
		return WritebackInfo{}, false
	}
	return LastWritebackInfo()
}

// LastWritebackError returns the native error number from drop-file writeback.
// The second result becomes true after accounting finishes, even on carrier loss.
// Zero then means no failure, including when writeback was disabled.
func LastWritebackError() (int, bool) {
	code := native.WritebackError()
	if code < 0 {
		return 0, false
	}
	return code, true
}

// WritebackError reports the result even after ErrSessionEnded.
func (d *Door) WritebackError() (int, bool) {
	if d == nil || d.state == nil {
		return 0, false
	}
	return LastWritebackError()
}

// SetSilent changes silent mode for subsequent local activity.
// It does not create a display or repeat startup prompts.
func (d *Door) SetSilent(silent bool) error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	return s.result("silent mode", native.SetSilent(silent))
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
