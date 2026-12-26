package opendoors

import (
	"sync"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// Glyph occupies one or two cells. Attribute is the classic PC fallback.
// Foreground and Background are independent ANSI palette indices.
type Glyph struct {
	Character                                rune
	Width, Attribute, Foreground, Background byte
}

// CanvasMode opts into capabilities independently. Wide requires UTF8.
type CanvasMode struct{ UTF8, Indexed, Wide bool }

// CanvasCapabilities reports the effective features of a requested mode.
// BMPOnly limits Unicode output to a single UTF-16 code unit per cell.
type CanvasCapabilities struct {
	Unicode, Indexed, Wide, BMPOnly bool
	_                               struct{}
}

func (c *Canvas) capabilities(t native.Editor, target Destination, mode CanvasMode) (CanvasCapabilities, error) {
	var caps CanvasCapabilities
	if (target != OutputLocal && target != OutputRemote) || (mode.Wide && !mode.UTF8) {
		return caps, ErrInvalidParameter
	}
	err := c.use(func(grid native.Canvas) error {
		var ok bool
		caps.Unicode, caps.Indexed, caps.Wide, caps.BMPOnly, ok = grid.Capabilities(t, target == OutputRemote, mode.UTF8, mode.Indexed, mode.Wide)
		if !ok {
			return ErrUnsupported
		}
		return nil
	})
	return caps, err
}

// CanvasCapabilities checks a single destination without drawing a frame.
func (d *Door) CanvasCapabilities(frame *Canvas, target Destination, mode CanvasMode) (CanvasCapabilities, error) {
	s, err := d.enter()
	if err != nil {
		return CanvasCapabilities{}, err
	}
	defer s.mu.Unlock()
	return frame.capabilities(native.Editor{}, target, mode)
}

// CanvasCapabilities checks the editor backend without painting.
func (t *LocalTerminal) CanvasCapabilities(frame *Canvas, mode CanvasMode) (CanvasCapabilities, error) {
	if t == nil || t.state == nil {
		return CanvasCapabilities{}, ErrInvalidParameter
	}
	s := t.state
	s.mu.Lock()
	defer s.mu.Unlock()
	if !s.handle.Valid() {
		return CanvasCapabilities{}, ErrInvalidParameter
	}
	return frame.capabilities(s.handle, OutputLocal, mode)
}

// Canvas retains a frame and a separate baseline for each destination.
// Copies share ownership. Call Close when finished.
type Canvas struct{ state *canvasState }
type canvasState struct {
	mu   sync.Mutex
	grid native.Canvas
}

// NewCanvas creates a blank grid independently of a session.
func NewCanvas(columns, rows int) (*Canvas, error) {
	if columns < 1 || rows < 1 || columns > 65535 || rows > 65535 || columns > 1048576/rows {
		return nil, ErrInvalidParameter
	}
	grid := native.NewCanvas(columns, rows)
	if !grid.Valid() {
		return nil, ErrNative
	}
	return &Canvas{&canvasState{grid: grid}}, nil
}

func (c *Canvas) use(fn func(native.Canvas) error) error {
	if c == nil || c.state == nil {
		return ErrInvalidParameter
	}
	s := c.state
	if !s.mu.TryLock() {
		return ErrBusy
	}
	defer s.mu.Unlock()
	if !s.grid.Valid() {
		return ErrInvalidParameter
	}
	return fn(s.grid)
}

// Put replaces a zero-based cell, clearing any overlapping wide glyph.
func (c *Canvas) Put(column, row int, g Glyph) error {
	return c.use(func(grid native.Canvas) error {
		if column < 0 || row < 0 || column > 65535 || row > 65535 || !grid.Put(column, row, g.Character, g.Width, g.Attribute, g.Foreground, g.Background) {
			return ErrInvalidParameter
		}
		return nil
	})
}

// Invalidate requests a full repaint on one destination.
func (c *Canvas) Invalidate(target Destination) error {
	return c.use(func(grid native.Canvas) error {
		if target != OutputRemote && target != OutputLocal {
			return ErrInvalidParameter
		}
		grid.Invalidate(target == OutputRemote)
		return nil
	})
}

// Close releases the grid. Concurrent use returns ErrBusy.
func (c *Canvas) Close() error {
	if c == nil || c.state == nil {
		return nil
	}
	s := c.state
	if !s.mu.TryLock() {
		return ErrBusy
	}
	defer s.mu.Unlock()
	s.grid.Close()
	s.grid = native.Canvas{}
	return nil
}

// Present draws changed runs on a single session destination.
func (d *Door) Present(frame *Canvas, target Destination, mode CanvasMode) error {
	return d.PresentAt(frame, target, mode, 0, 0)
}

// PresentAt offsets and clips the frame. The application owns vacated cells.
func (d *Door) PresentAt(frame *Canvas, target Destination, mode CanvasMode, left, top int) error {
	if left < 0 || top < 0 || left > 65535 || top > 65535 {
		return ErrInvalidParameter
	}
	if (target != OutputLocal && target != OutputRemote) || (mode.Wide && !mode.UTF8) {
		return ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	return frame.use(func(grid native.Canvas) error {
		return s.result("present canvas", grid.Present(native.Editor{}, target == OutputRemote, mode.UTF8, mode.Indexed, mode.Wide, left, top))
	})
}

// Present paints the current editor viewport without starting a door.
func (t *LocalTerminal) Present(frame *Canvas, mode CanvasMode) error {
	return t.PresentAt(frame, mode, 0, 0)
}

// PresentAt offsets and clips the frame. The application owns vacated cells.
func (t *LocalTerminal) PresentAt(frame *Canvas, mode CanvasMode, left, top int) error {
	if left < 0 || top < 0 || left > 65535 || top > 65535 {
		return ErrInvalidParameter
	}
	if t == nil || t.state == nil || (mode.Wide && !mode.UTF8) {
		return ErrInvalidParameter
	}
	s := t.state
	s.mu.Lock()
	defer s.mu.Unlock()
	if !s.handle.Valid() {
		return ErrInvalidParameter
	}
	return frame.use(func(grid native.Canvas) error {
		return failure("present editor canvas", grid.Present(s.handle, false, mode.UTF8, mode.Indexed, mode.Wide, left, top))
	})
}
