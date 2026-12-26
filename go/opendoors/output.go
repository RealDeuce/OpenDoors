package opendoors

import (
	"bytes"
	"fmt"
	"math"
	"runtime"
	"strings"
	"unicode/utf8"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// Pager tracks logical lines across CP437 chunks, including split CRLF.
// Rows zero enables nonstop output. Set Lines to account for a header.
type Pager struct {
	Rows, Lines uint16
	afterCR     bool
}

// FinishPage flushes a final standalone CR once without prompting.
func (d *Door) FinishPage(page *Pager) error {
	if page == nil {
		return ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	if err := s.result("finish page", native.FinishPage(page.afterCR)); err != nil {
		return err
	}
	page.afterCR = false
	return nil
}

// PageChunk displays through the next page boundary. For nonempty input,
// zero consumed bytes asks the application to prompt. Reset Lines before
// retrying the remaining bytes, set Rows to zero for nonstop or stop here.
// Call FinishPage at end of input to flush a trailing carriage return.
func (d *Door) PageChunk(page *Pager, data []byte) (int, error) {
	if page == nil || len(data) > math.MaxInt32 {
		return 0, ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return 0, err
	}
	defer s.mu.Unlock()
	n, lines, after, code := native.PageChunk(page.Rows, page.Lines, page.afterCR, data)
	if err := s.result("page chunk", code); err != nil {
		return 0, err
	}
	page.Lines, page.afterCR = lines, after
	return n, nil
}

// Destination selects where to send a counted or emulated display stream.
type Destination uint8

const (
	OutputBoth Destination = iota
	OutputRemote
	OutputLocal
)

// Print formats like fmt.Sprint. Bare LF becomes CRLF. A standalone CR
// retains its terminal effect. Display acceptance cannot confirm delivery.
func (d *Door) Print(a ...any) error { return d.print(fmt.Sprint(a...)) }

// Println formats like fmt.Sprintln and terminates the line with CRLF.
func (d *Door) Println(a ...any) error { return d.print(fmt.Sprintln(a...)) }

// Printf uses Go formatting. Backticks and percent signs in the resulting
// text are literal. Use SetColor for color changes.
func (d *Door) Printf(format string, a ...any) error { return d.print(fmt.Sprintf(format, a...)) }

func (d *Door) print(text string) error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	return s.text(text, false)
}

// SupportsColor reports whether the session can change text attributes.
func (d *Door) SupportsColor() (bool, error) {
	s, err := d.enter()
	if err != nil {
		return false, err
	}
	defer s.mu.Unlock()
	return native.SupportsColor(), nil
}

// SupportsCursor reports whether cursor positioning is available.
func (d *Door) SupportsCursor() (bool, error) {
	s, err := d.enter()
	if err != nil {
		return false, err
	}
	defer s.mu.Unlock()
	return native.SupportsCursor(), nil
}

// LiteralRun pairs literal text with a packed PC color attribute.
type LiteralRun struct {
	Text      string
	Attribute byte
}

// PrintBatch encodes the entire batch before output. It changes colors only
// between different attributes and restores the original colors once.
func (d *Door) PrintBatch(runs []LiteralRun) error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	if len(runs) > math.MaxInt32 {
		return ErrInvalidParameter
	}
	data := make([][]byte, len(runs))
	colors := make([]byte, len(runs))
	for i, r := range runs {
		encoded, err := encode437(r.Text, s.policy)
		if err != nil {
			return err
		}
		data[i] = normalizeLines(encoded, false)
		if len(data[i]) > math.MaxInt32 {
			return ErrInvalidParameter
		}
		colors[i] = r.Attribute
	}
	return s.result("print batch", native.PrintBatch(data, colors))
}

// PrintLiteral displays text in temporary colors where supported.
func (d *Door) PrintLiteral(text string, fg, bg Color) error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	if fg > White || bg > White {
		return ErrInvalidParameter
	}
	attr := byte(fg | bg<<4)
	return s.displayText(text, false, &attr)
}

func (s *session) text(text string, previousCR bool) error {
	return s.displayText(text, previousCR, nil)
}

func (s *session) displayText(text string, previousCR bool, attr *byte) error {
	encoded, err := encode437(text, s.policy)
	if err != nil {
		return err
	}
	data := normalizeLines(encoded, previousCR)
	if len(data) > math.MaxInt32 {
		return ErrInvalidParameter
	}
	if attr != nil {
		return s.result("print literal", native.Literal(data, *attr))
	}
	return s.result("print", native.Display(data, true))
}

func normalizeLines(encoded string, previousCR bool) []byte {
	data := make([]byte, 0, len(encoded))
	for i := 0; i < len(encoded); i++ {
		if encoded[i] == '\n' && !previousCR {
			data = append(data, '\r')
		}
		data = append(data, encoded[i])
		previousCR = encoded[i] == '\r'
	}
	return data
}

// TextWriter returns a UTF-8 stream for use with fmt and text/template.
// Use one writer per stream and Flush before switching to other I/O.
func (d *Door) TextWriter() *TextWriter { return &TextWriter{door: d} }

// TextWriter keeps at most one incomplete UTF-8 sequence across writes.
type TextWriter struct {
	door       *Door
	prefix     string
	previousCR bool
}

// Write counts accepted UTF-8 bytes including an incomplete final sequence.
// In strict mode an encoding error rejects this entire write.
func (w *TextWriter) Write(p []byte) (int, error) {
	s, err := w.door.enter()
	if err != nil {
		return 0, err
	}
	defer s.mu.Unlock()
	text := w.prefix + string(p)
	end := len(text)
	for i := len(text) - 1; i >= 0 && i >= len(text)-utf8.UTFMax; i-- {
		if utf8.RuneStart(text[i]) {
			if !utf8.FullRuneInString(text[i:]) {
				end = i
			}
			break
		}
	}
	if end != 0 {
		if err := s.text(text[:end], w.previousCR); err != nil {
			return 0, err
		}
		w.previousCR = text[end-1] == '\r'
	}
	w.prefix = strings.Clone(text[end:])
	return len(p), nil
}

// Flush finishes the stream and flushes native standard output when used.
// It cannot confirm delivery to a remote caller. In strict mode an incomplete
// rune is left pending and returns ErrEncoding. In replacement mode it emits
// one '?'.
func (w *TextWriter) Flush() error {
	s, err := w.door.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	if w.prefix != "" {
		if s.policy == Strict {
			return ErrEncoding
		}
		if err := s.text("?", false); err != nil {
			return err
		}
		w.prefix = ""
	}
	w.previousCR = false
	return s.result("flush", native.Flush())
}

// WriteEncoded displays counted CP437 bytes, including NUL. V6 performs
// native output conversion for the connection. Local-only is unsupported.
func (d *Door) WriteEncoded(p []byte, to Destination) error {
	if len(p) > math.MaxInt32 || to > OutputLocal {
		return ErrInvalidParameter
	}
	if to == OutputLocal {
		return ErrUnsupported
	}
	return d.command("display", func() int { return native.Display(p, to == OutputBoth) })
}

// WriteEmulated interprets trusted native display codes. V6 supports
// both destinations or local output and requires a NUL-free stream.
func (d *Door) WriteEmulated(p []byte, to Destination) error {
	if len(p) > math.MaxInt32 || to > OutputLocal || bytes.IndexByte(p, 0) >= 0 {
		return ErrInvalidParameter
	}
	if to == OutputRemote {
		return ErrUnsupported
	}
	return d.command("emulate", func() int { return native.Emulate(p, to == OutputBoth) })
}

// SendFile displays a trusted display file. An extensionless name selects
// a format appropriate for the caller's terminal.
func (d *Door) SendFile(path string) error {
	if err := validatePath(path); err != nil {
		return err
	}
	return d.command("display file", func() int { return native.SendFile(path) })
}

func validatePath(path string) error {
	if path == "" || strings.IndexByte(path, 0) >= 0 {
		return ErrInvalidParameter
	}
	if runtime.GOOS == "windows" {
		for _, r := range path {
			if r > 127 {
				return ErrEncoding
			}
		}
	}
	return nil
}
