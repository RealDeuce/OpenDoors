package opendoors

import (
	"errors"
	"time"
	"unicode/utf8"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// ErrCancelled indicates that the caller pressed the configured cancel key.
var ErrCancelled = errors.New("opendoors: prompt cancelled")

// ErrInvalidInput indicates an overlong or unrepresentable response.
var ErrInvalidInput = errors.New("opendoors: invalid input")

// ReadOptions controls one prompt. The zero value edits silently with no
// trailing newline or deadline. Mask is a printable CP437 byte used with Echo.
// Cancel is a character code (zero disables cancellation). Deadline, when set,
// is absolute session time as returned by [Door.Elapsed].
type ReadOptions struct {
	Echo, Newline, NoEdit bool
	Mask, Cancel          byte
	Deadline              *time.Duration
	_                     struct{}
}

func (d *Door) readPrompt(capacity int, choices *string, asText bool, fallback rune, o ReadOptions) ([]byte, error) {
	if capacity < 1 || capacity > 65534 {
		return nil, ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return nil, err
	}
	defer s.mu.Unlock()
	if s.pendingCharacter() {
		return nil, ErrUnsupported
	}
	opts := native.PromptOptions{Echo: o.Echo, Newline: o.Newline, NoEdit: o.NoEdit, Mask: o.Mask, Cancel: o.Cancel,
		UTF8: asText, Default: fallback, AfterCR: s.decoder.afterCR}
	if o.Deadline != nil {
		opts.End, err = absolute(*o.Deadline)
		if err != nil {
			return nil, err
		}
	}
	data, status, code := native.Prompt(capacity, choices, opts)
	if err := s.result("prompt", code); err != nil {
		return nil, err
	}
	s.decoder.afterCR = [2]bool{}
	switch status {
	case native.ReadOK:
		return data, nil
	case native.ReadInvalid:
		return nil, ErrInvalidInput
	case native.ReadTimeout:
		return nil, ErrTimeout
	default:
		return nil, ErrCancelled
	}
}

// ReadLineWith reads a line of up to capacity UTF-8 bytes (1 through 65534).
func (d *Door) ReadLineWith(capacity int, o ReadOptions) (string, error) {
	data, err := d.readPrompt(capacity, nil, true, 0, o)
	return string(data), err
}

// ReadCP437 reads up to capacity CP437 bytes and rejects unmappable input.
func (d *Door) ReadCP437(capacity int, o ReadOptions) ([]byte, error) {
	return d.readPrompt(capacity, nil, false, 0, o)
}

// ReadChar skips extended keys and returns a printable character or CR.
func (d *Door) ReadChar(o ReadOptions) (rune, error) {
	keys := ""
	data, err := d.readPrompt(4, &keys, true, 0, o)
	if err != nil {
		return 0, err
	}
	r, _ := utf8.DecodeRune(data)
	return r, nil
}

// AnswerWith returns the matching printable ASCII choice. A nonzero fallback
// selects the matching choice on Enter. Matching ignores ASCII case.
func (d *Door) AnswerWith(choices string, fallback rune, o ReadOptions) (rune, error) {
	if !printable(choices) {
		return 0, ErrInvalidParameter
	}
	data, err := d.readPrompt(1, &choices, false, fallback, o)
	if err != nil {
		return 0, err
	}
	return rune(data[0]), nil
}
