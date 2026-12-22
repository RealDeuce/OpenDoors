package opendoors

import (
	"errors"
	"math"
	"strings"
	"unicode/utf8"

	"github.com/RealDeuce/OpenDoors/go/opendoors/internal/native"
)

func (s *session) encoded(text string) (string, error) {
	if strings.IndexByte(text, 0) >= 0 {
		return "", ErrInvalidParameter
	}
	return encode437(text, s.policy)
}

// ReadCells copies an inclusive rectangle in row-major order.
func (d *Door) ReadCells(r Rect) ([]Cell, error) { return d.cells(r, nil, false) }

// WriteCells draws exactly one cell per position, preserving the cursor.
func (d *Door) WriteCells(r Rect, cells []Cell) error {
	_, err := d.cells(r, cells, true)
	return err
}

func (d *Door) cells(r Rect, cells []Cell, write bool) ([]Cell, error) {
	if !r.valid() {
		return nil, ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return nil, err
	}
	defer s.mu.Unlock()
	// Probe the active window before computing a size or allocating.
	if _, _, code := native.Cell(r.Bottom, r.Right); code != 0 {
		return nil, s.result("cell bounds", code)
	}
	n := (r.Bottom - r.Top + 1) * (r.Right - r.Left + 1)
	if write && len(cells) != n {
		return nil, ErrInvalidParameter
	}
	data, err := cellData(cells, n, s.policy)
	if err != nil {
		return nil, err
	}
	if err := s.result("screen cells", native.Cells(r.Left, r.Top, r.Right, r.Bottom, data, write)); err != nil {
		return nil, err
	}
	if !write {
		cells = decodeCells(data)
	}
	return cells, nil
}

func cellData(cells []Cell, n int, policy EncodingErrors) ([]byte, error) {
	data := make([]byte, n*2)
	if cells != nil {
		for i, c := range cells {
			b, ok := codePage[c.Rune]
			if c.Rune >= 0 && c.Rune < 128 {
				b = byte(c.Rune)
			} else if !ok {
				if policy == Strict {
					return nil, ErrEncoding
				}
				b = '?'
			}
			data[2*i], data[2*i+1] = b, c.Attribute
		}
	}
	return data, nil
}

func decodeCells(data []byte) []Cell {
	cells := make([]Cell, len(data)/2)
	for i := range cells {
		cells[i] = Cell{character(data[i*2]), data[i*2+1]}
	}
	return cells
}

// ScrollWithoutClear allows ANSI to skip clearing exposed rows. Redraw them immediately.
func (d *Door) ScrollWithoutClear(r Rect, distance int) error {
	if !r.valid() || distance < math.MinInt32 || distance > math.MaxInt32 {
		return ErrInvalidParameter
	}
	return d.command("scroll", func() int { return native.Scroll(r.Left, r.Top, r.Right, r.Bottom, distance, true) })
}

// ScreenSnapshotSize reports the storage required by SaveScreen, in bytes.
func (d *Door) ScreenSnapshotSize() (int, error) {
	s, err := d.enter()
	if err != nil {
		return 0, err
	}
	defer s.mu.Unlock()
	n, code := native.ScreenSize()
	return n, s.result("screen size", code)
}

// LocalScreen holds the legacy 80-column operator presentation.
type LocalScreen struct {
	owner *session
	data  *native.LocalScreen
}

// SaveLocalScreen captures the local presentation even during a remote call.
func (d *Door) SaveLocalScreen() (*LocalScreen, error) {
	s, err := d.enter()
	if err != nil {
		return nil, err
	}
	defer s.mu.Unlock()
	snapshot := &LocalScreen{owner: s, data: new(native.LocalScreen)}
	if err := s.result("save local screen", native.SaveLocal(snapshot.data)); err != nil {
		return nil, err
	}
	return snapshot, nil
}

// RestoreLocalScreen restores a legacy snapshot from this session.
func (d *Door) RestoreLocalScreen(snapshot *LocalScreen) error {
	if d == nil || snapshot == nil || snapshot.owner != d.state {
		return ErrInvalidParameter
	}
	return d.command("restore local screen", func() int { return native.RestoreLocal(snapshot.data) })
}

// WindowStyle uses complete IBM attributes for the three parts of a window.
type WindowStyle struct {
	Title                     string
	Border, Heading, Interior byte
}

// WithWindow draws a bordered window, restoring the underlying cells on return
// or panic. Nested windows close in reverse order. Coordinates stay absolute.
func (d *Door) WithWindow(r Rect, style WindowStyle, work func() error) (err error) {
	if work == nil || !r.valid() || r.Right >= 80 || r.Bottom >= 25 || r.Right-r.Left < 2 || r.Bottom-r.Top < 2 {
		return ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return err
	}
	var window native.Window
	err = func() error {
		defer s.mu.Unlock()
		title, e := s.encoded(style.Title)
		if e != nil {
			return e
		}
		var code int
		window, code = native.OpenWindow(r.Left, r.Top, r.Right, r.Bottom, title, style.Border, style.Heading, style.Interior)
		return s.result("open window", code)
	}()
	if err != nil {
		return err
	}
	defer func() {
		s.mu.Lock()
		defer s.mu.Unlock()
		if e := s.result("close window", window.Close(s.ended)); e != nil {
			err = errors.Join(err, e)
		}
	}()
	return work()
}

// ParseAttribute interprets a color description using the session's color names.
func (d *Door) ParseAttribute(description string) (byte, error) {
	s, err := d.enter()
	if err != nil {
		return 0, err
	}
	defer s.mu.Unlock()
	text, err := s.encoded(description)
	if err != nil {
		return 0, err
	}
	a, code := native.ParseAttribute(text)
	return a, s.result("parse color", code)
}

// PrintMarkup interprets configured color codes in trusted text. Percent signs
// and line endings are literal.
func (d *Door) PrintMarkup(text string) error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	data, err := s.encoded(text)
	if err != nil {
		return err
	}
	return s.result("markup", native.Markup(data))
}

// Repeat displays a cell using AVATAR compression when available.
func (d *Door) Repeat(ch rune, count int) error {
	if count < 0 || count > math.MaxInt32 || !utf8.ValidRune(ch) {
		return ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	data, err := encode437(string(ch), s.policy)
	if err != nil {
		return err
	}
	return s.result("repeat", native.Repeat(data[0], count))
}
