package opendoors

import (
	"errors"
	"fmt"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// Use errors.Is to recognize session and operation failures.
var (
	ErrDisconnected       = errors.New("opendoors: disconnected")
	ErrNoANSI             = errors.New("opendoors: ANSI unavailable")
	ErrNoRemote           = errors.New("opendoors: no remote connection")
	ErrUnsupported        = errors.New("opendoors: unsupported operation")
	ErrEncoding           = errors.New("opendoors: text encoding error")
	ErrAlreadyInitialized = errors.New("opendoors: initialization already attempted")
	ErrInvalidParameter   = errors.New("opendoors: invalid parameter")
	ErrBusy               = errors.New("opendoors: concurrent operation")
	ErrSessionEnded       = errors.New("opendoors: session ended")
	ErrInitialization     = errors.New("opendoors: initialization failed")
	ErrNative             = errors.New("opendoors: native operation failed")
)

// OpError identifies the failed operation and its native diagnostic.
type OpError struct {
	Op         string
	NativeCode int // Backend-specific diagnostic. Use errors.Is for portable decisions.
	Err        error
}

// Error includes the operation, underlying error and native diagnostic.
func (e *OpError) Error() string {
	return fmt.Sprintf("%s: %v (native code %d)", e.Op, e.Err, e.NativeCode)
}

// Unwrap exposes the underlying error for [errors.Is] and [errors.As].
func (e *OpError) Unwrap() error { return e.Err }

func initializationError(err error) error {
	return fmt.Errorf("%w: %w", ErrInitialization, err)
}

func failure(op string, code int) error {
	cause := ErrNative
	switch code {
	case 0:
		return nil
	case native.Parameter:
		cause = ErrInvalidParameter
	case native.NoANSI:
		cause = ErrNoANSI
	case native.NoRemote:
		cause = ErrNoRemote
	case native.Unsupported:
		cause = ErrUnsupported
	case native.Invalid:
		return ErrInvalidParameter
	case native.Ended:
		return ErrSessionEnded
	}
	return &OpError{Op: op, NativeCode: code, Err: cause}
}
