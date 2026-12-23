package opendoors

import (
	"bytes"
	"fmt"
	"math"
	"strings"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// Console provides local-only operations during Personality.Draw on bundled
// Windows console builds. All copies expire when the callback returns.
type Console struct{ ctx *HookContext }

// Settings copies the session records during a drawing callback.
func (c *Console) Settings() (Settings, error) {
	if c == nil {
		return Settings{}, ErrSessionEnded
	}
	return c.ctx.Settings()
}

// UpdateSettings edits session records during a drawing callback.
func (c *Console) UpdateSettings(edit func(*Settings) error) error {
	if c == nil {
		return ErrSessionEnded
	}
	return c.ctx.UpdateSettings(edit)
}

func (c *Console) check() error {
	if c == nil || c.ctx == nil || !c.ctx.scope.active {
		return ErrSessionEnded
	}
	return nil
}

func (c *Console) command(op, x, y int, data []byte) error {
	if err := c.check(); err != nil {
		return err
	}
	return failure("operator console", native.ConsoleCommand(op, x, y, data))
}

// Bounds returns the inclusive, zero-based limits of the active local window.
func (c *Console) Bounds() (Rect, error) {
	var data [2]byte
	if err := c.command(native.ConsoleBounds, 0, 0, data[:]); err != nil {
		return Rect{}, err
	}
	return Rect{Right: int(data[0]), Bottom: int(data[1])}, nil
}

// SetCursor moves to a zero-based local position.
func (c *Console) SetCursor(row, col int) error {
	bounds, err := c.Bounds()
	if err != nil {
		return err
	}
	if !position(row, col) || row > bounds.Bottom || col > bounds.Right {
		return ErrInvalidParameter
	}
	return c.command(native.ConsolePosition, col, row, nil)
}

// SetAttribute selects a complete IBM text attribute.
func (c *Console) SetAttribute(attr byte) error {
	return c.command(native.ConsoleAttribute, int(attr), 0, nil)
}

// Printf formats Go text and writes CP437 cells to the operator display only.
func (c *Console) Printf(format string, args ...any) error {
	if err := c.check(); err != nil {
		return err
	}
	text, err := encode437(fmt.Sprintf(format, args...), c.ctx.scope.policy)
	if err != nil {
		return err
	}
	if len(text) > math.MaxInt32 {
		return ErrInvalidParameter
	}
	return c.command(native.ConsolePrint, len(text), 0, []byte(text))
}

// ReadCells copies a local rectangle, including its attributes.
func (c *Console) ReadCells(r Rect) ([]Cell, error) { return c.cells(r, nil, false) }

// WriteCells restores a local rectangle in row-major order.
func (c *Console) WriteCells(r Rect, cells []Cell) error {
	_, err := c.cells(r, cells, true)
	return err
}

func (c *Console) cells(r Rect, cells []Cell, write bool) ([]Cell, error) {
	if err := c.check(); err != nil {
		return nil, err
	}
	bounds, err := c.Bounds()
	if err != nil {
		return nil, err
	}
	if !r.valid() || r.Right > bounds.Right || r.Bottom > bounds.Bottom {
		return nil, ErrInvalidParameter
	}
	n := (r.Right - r.Left + 1) * (r.Bottom - r.Top + 1)
	if write && len(cells) != n {
		return nil, ErrInvalidParameter
	}
	data, err := cellData(cells, n, c.ctx.scope.policy)
	if err != nil {
		return nil, err
	}
	if err = failure("operator cells", native.ConsoleCells(write, r.Left, r.Top, r.Right, r.Bottom, data)); err != nil {
		return nil, err
	}
	if !write {
		cells = decodeCells(data)
	}
	return cells, nil
}

// AddKey registers a personality key.
func (c *Console) AddKey(key uint16) error { return c.command(native.ConsoleAddKey, int(key), 0, nil) }

// RemoveKey unregisters a personality key.
func (c *Console) RemoveKey(key uint16) error {
	return c.command(native.ConsoleRemoveKey, int(key), 0, nil)
}

// RequestUpdate schedules a local status line refresh.
func (c *Console) RequestUpdate() error { return c.command(native.ConsoleUpdate, 0, 0, nil) }

func (c *Console) text(op int) (string, error) {
	var data [80]byte
	if err := c.command(op, 0, 0, data[:]); err != nil {
		return "", err
	}
	value, _, _ := bytes.Cut(data[:], []byte{0})
	return decode437(string(value)), nil
}

// Age returns the native age display or "?" if unavailable.
func (c *Console) Age() (string, error) { return c.text(native.ConsoleAge) }

// StatusText copies the shared personality work string.
func (c *Console) StatusText() (string, error) { return c.text(native.ConsoleGetStatus) }

// SetStatusText sets the shared work string to at most 79 CP437 cells.
func (c *Console) SetStatusText(text string) error {
	if err := c.check(); err != nil {
		return err
	}
	data, err := encode437(text, c.ctx.scope.policy)
	if err != nil {
		return err
	}
	if len(data) > 79 || strings.IndexByte(data, 0) >= 0 {
		return ErrInvalidParameter
	}
	var buf [80]byte
	copy(buf[:], data)
	return c.command(native.ConsoleSetStatus, 0, 0, buf[:])
}
