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
	Mask                  byte
	Cancel                rune
	Discard               bool // Ignore excess and unrepresentable line input. Integers stay strict.
	CP437Only             bool // Skip unmappable characters before echo in ReadChar only.
	Controls              bool // Allow controls except NUL in ReadChar. Remote DEL is skipped as extended Delete.
	Deadline              *time.Duration
	_                     struct{}
}

// IntOptions configures a decimal prompt. A nil Invalid returns ErrInvalidInput.
// Otherwise the prompt prints the supplied message and retries under the
// original deadline. A nil Default rejects an empty response.
type IntOptions struct {
	ReadOptions
	Default *int32
	Invalid *string
	_       struct{}
}

// Pause prints a literal prompt and waits for a key or just Enter.
// Empty text selects the built-in prompt. Extended keys return zero.
// Only the deadline in o applies.
func (d *Door) Pause(message string, enterOnly bool, o ReadOptions) (rune, error) {
	return d.PauseWith(message, enterOnly, o, true, nil)
}

// PauseWith lets a pause omit CRLF and temporarily set the prompt attribute.
// A nil attribute uses the current colors. Plain terminals ignore colors.
func (d *Door) PauseWith(message string, enterOnly bool, o ReadOptions, newline bool, attribute *byte) (rune, error) {
	s, err := d.enter()
	if err != nil {
		return 0, err
	}
	defer s.mu.Unlock()
	opts, err := s.prepareRead(o)
	if err != nil {
		return 0, err
	}
	text, err := s.encoded(message)
	if err != nil {
		return 0, err
	}
	key, status, code := native.Pause(text, enterOnly, opts, newline, attribute)
	return key, s.promptResult(status, code)
}

// ChoicePage describes one aligned page of up to nine records.
// Empty navigation strings use the default P, N and Q legends.
type ChoicePage struct {
	First, Total                    uint32
	Size                            uint16
	LabelAttribute, PromptAttribute byte
	Previous, Next, Quit            string
	_                               struct{}
}

// SelectPage returns an absolute index and true for a selection.
// False with no error requests the page starting at the returned index.
// Q or Escape returns ErrCancelled.
func (d *Door) SelectPage(items []string, p ChoicePage, o ReadOptions) (uint32, bool, error) {
	if len(items) < 1 || len(items) > 9 {
		return 0, false, ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return 0, false, err
	}
	defer s.mu.Unlock()
	opts, err := s.prepareRead(o)
	if err != nil {
		return 0, false, err
	}
	labels := make([]string, len(items)+3)
	copy(labels, items)
	copy(labels[len(items):], []string{p.Previous, p.Next, p.Quit})
	for i, text := range labels {
		labels[i], err = s.encoded(text)
		if err != nil {
			return 0, false, err
		}
	}
	index, status, code := native.SelectPage(labels, p.First, p.Total, p.Size, p.LabelAttribute, p.PromptAttribute, opts)
	nav := status == native.ReadPage
	if nav {
		status = native.ReadOK
	}
	err = s.promptResult(status, code)
	return index, !nav && err == nil, err
}

// Select shows one to nine labels per page and returns the original
// zero-based index. Q or Escape returns ErrCancelled. Only the deadline applies.
func (d *Door) Select(items []string, pageSize int, o ReadOptions) (int, error) {
	if len(items) < 1 || len(items) > 65535 || pageSize < 1 || pageSize > 9 {
		return 0, ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return 0, err
	}
	defer s.mu.Unlock()
	opts, err := s.prepareRead(o)
	if err != nil {
		return 0, err
	}
	labels := make([]string, len(items))
	for i, item := range items {
		labels[i], err = s.encoded(item)
		if err != nil {
			return 0, err
		}
	}
	index, status, code := native.Select(labels, pageSize, opts)
	return index, s.promptResult(status, code)
}

// ReadInt accepts an optional sign and decimal digits in the inclusive range.
func (d *Door) ReadInt(minimum, maximum int32, o IntOptions) (int32, error) {
	return d.readInt(minimum, maximum, o, -1)
}

// ReadIntStyled uses a temporary PC attribute for Invalid retry messages.
func (d *Door) ReadIntStyled(minimum, maximum int32, o IntOptions, attribute byte) (int32, error) {
	return d.readInt(minimum, maximum, o, int(attribute))
}

func (d *Door) readInt(minimum, maximum int32, o IntOptions, attribute int) (int32, error) {
	s, err := d.enter()
	if err != nil {
		return 0, err
	}
	defer s.mu.Unlock()
	opts, err := s.prepareRead(o.ReadOptions)
	if err != nil {
		return 0, err
	}
	var invalid *string
	if o.Invalid != nil {
		msg, err := s.encoded(*o.Invalid)
		if err != nil {
			return 0, err
		}
		invalid = &msg
	}
	value, status, code := native.Integer(minimum, maximum, o.Default, invalid, opts, attribute)
	return value, s.promptResult(status, code)
}

func (s *session) prepareRead(o ReadOptions) (native.PromptOptions, error) {
	var err error
	if s.pendingCharacter() {
		return native.PromptOptions{}, ErrUnsupported
	}
	opts := native.PromptOptions{Echo: o.Echo, Newline: o.Newline, NoEdit: o.NoEdit, Mask: o.Mask, Cancel: o.Cancel,
		AfterCR: s.decoder.afterCR, Discard: o.Discard, Controls: o.Controls, CP437Only: o.CP437Only}
	if o.Deadline != nil {
		opts.End, err = absolute(*o.Deadline)
		if err != nil {
			return native.PromptOptions{}, err
		}
	}
	return opts, nil
}

func (s *session) promptResult(status, code int) error {
	if err := s.result("prompt", code); err != nil {
		return err
	}
	s.decoder.afterCR = [2]bool{}
	switch status {
	case native.ReadOK:
		return nil
	case native.ReadInvalid:
		return ErrInvalidInput
	case native.ReadTimeout:
		return ErrTimeout
	default:
		return ErrCancelled
	}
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
	opts, err := s.prepareRead(o)
	if err != nil {
		return nil, err
	}
	opts.UTF8, opts.Default = asText, fallback
	data, status, code := native.Prompt(capacity, choices, opts)
	if err := s.promptResult(status, code); err != nil {
		return nil, err
	}
	return data, nil
}

// ReadLineWith reads a line of up to capacity UTF-8 bytes (1 through 65534).
func (d *Door) ReadLineWith(capacity int, o ReadOptions) (string, error) {
	data, err := d.readPrompt(capacity, nil, true, 0, o)
	return string(data), err
}

// ReadCP437 reads up to capacity CP437 bytes and rejects unmappable input by default.
func (d *Door) ReadCP437(capacity int, o ReadOptions) ([]byte, error) {
	return d.readPrompt(capacity, nil, false, 0, o)
}

// ReadChar skips extended keys and returns a printable character or CR by default.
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
