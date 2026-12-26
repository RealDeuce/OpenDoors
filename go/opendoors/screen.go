package opendoors

import "github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"

// Color is an IBM PC palette index. Bright backgrounds can blink.
type Color uint8

const (
	Black Color = iota
	Blue
	Green
	Cyan
	Red
	Magenta
	Brown
	Grey
	DarkGrey
	LightBlue
	LightGreen
	LightCyan
	LightRed
	LightMagenta
	Yellow
	White
)

// Cell is the character and attribute in the local terminal model.
type Cell struct {
	Rune      rune
	Attribute byte
}

// Rect uses inclusive, zero-based edges in the active window.
type Rect struct{ Left, Top, Right, Bottom int }

// Screen is an opaque snapshot tied to the session and dimensions that created it.
type Screen struct {
	owner *session
	saved native.Snapshot
}

func position(row, col int) bool { return row >= 0 && col >= 0 && row <= 65535 && col <= 65535 }

func (r Rect) valid() bool {
	return position(r.Top, r.Left) && position(r.Bottom, r.Right) && r.Top <= r.Bottom && r.Left <= r.Right
}

func (d *Door) command(name string, call func() int) error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	return s.result(name, call())
}

// ClearScreen erases the active window.
func (d *Door) ClearScreen() error { return d.command("clear screen", native.ClearScreen) }

// ClearLine erases from the cursor to the end of the line.
func (d *Door) ClearLine() error { return d.command("clear line", native.ClearLine) }

// SetColor sets the foreground and background colors.
func (d *Door) SetColor(fg, bg Color) error {
	if fg > White || bg > White {
		return ErrInvalidParameter
	}
	return d.command("set color", func() int { return native.SetColor(byte(fg), byte(bg)) })
}

// SetAttribute applies an IBM PC attribute byte.
func (d *Door) SetAttribute(attr byte) error {
	return d.command("set attribute", func() int { return native.SetAttribute(attr) })
}

// SetCursor moves to a zero-based position in the active window.
func (d *Door) SetCursor(row, col int) error {
	if !position(row, col) {
		return ErrInvalidParameter
	}
	return d.command("set cursor", func() int { return native.SetCursor(row, col) })
}

// TrySetCursor returns false without an error if the zero-based position
// no longer fits the active window or the terminal's addressing range.
func (d *Door) TrySetCursor(row, col int) (bool, error) {
	if !position(row, col) {
		return false, ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return false, err
	}
	defer s.mu.Unlock()
	placed, code := native.TrySetCursor(row, col)
	return placed, s.result("try set cursor", code)
}

// Cursor returns the zero-based row and column in the active window.
func (d *Door) Cursor() (row, col int, err error) {
	s, err := d.enter()
	if err != nil {
		return 0, 0, err
	}
	defer s.mu.Unlock()
	row, col, code := native.Cursor()
	if err = s.result("cursor", code); err != nil {
		return 0, 0, err
	}
	if !position(row, col) {
		return 0, 0, ErrInvalidParameter
	}
	return row, col, nil
}

// Cell reads a single screen cell without moving the cursor.
func (d *Door) Cell(row, col int) (Cell, error) {
	if !position(row, col) {
		return Cell{}, ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return Cell{}, err
	}
	defer s.mu.Unlock()
	b, attr, code := native.Cell(row, col)
	if err := s.result("cell", code); err != nil {
		return Cell{}, err
	}
	return Cell{Rune: character(b), Attribute: attr}, nil
}

// DrawBox outlines a rectangle. V6 limits boxes to 80 columns by 25 rows.
func (d *Door) DrawBox(r Rect) error {
	if !r.valid() {
		return ErrInvalidParameter
	}
	return d.command("draw box", func() int { return native.DrawBox(r.Left, r.Top, r.Right, r.Bottom) })
}

// Scroll moves text up for positive distances and down for negative ones.
func (d *Door) Scroll(r Rect, distance int) error {
	if !r.valid() || distance < -32768 || distance > 32767 {
		return ErrInvalidParameter
	}
	return d.command("scroll", func() int { return native.Scroll(r.Left, r.Top, r.Right, r.Bottom, distance, false) })
}

// SaveScreen saves the active window and cursor state.
func (d *Door) SaveScreen() (*Screen, error) {
	s, err := d.enter()
	if err != nil {
		return nil, err
	}
	defer s.mu.Unlock()
	saved, code := native.SaveScreen()
	if err := s.result("save screen", code); err != nil {
		return nil, err
	}
	return &Screen{owner: s, saved: saved}, nil
}

// RestoreScreen restores an earlier snapshot with matching dimensions.
func (d *Door) RestoreScreen(screen *Screen) error {
	if screen == nil || d == nil || screen.owner != d.state {
		return ErrInvalidParameter
	}
	return d.command("restore screen", func() int { return native.RestoreScreen(screen.saved) })
}
