package opendoors

import (
	"image"
	"math"
	"time"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// BitmapMode describes an indexed operator display. Leave Aspect zero to
// use the pixel dimensions. Colors must be between 1 and 256.
type BitmapMode struct {
	Size, Aspect image.Point
	Colors       int
}

// Bitmap is usable only during the WithBitmap callback.
type Bitmap struct{ state *bitmapState }
type bitmapState struct {
	door    *Door
	mode    BitmapMode
	display native.Bitmap
	closed  bool
}

// WithBitmap switches the local operator window to indexed graphics and
// restores text mode on return or panic. An unavailable backend returns ErrUnsupported.
func (d *Door) WithBitmap(mode BitmapMode, work func(*Bitmap) error) error {
	w, h, x, y := mode.Size.X, mode.Size.Y, mode.Aspect.X, mode.Aspect.Y
	if work == nil || w < 1 || h < 1 || x < 0 || y < 0 || (x == 0) != (y == 0) || uint64(max(w, h, x, y)) > math.MaxUint32 || uint64(w)*uint64(h) > math.MaxUint32 || mode.Colors < 1 || mode.Colors > 256 {
		return ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return err
	}
	display, code := native.OpenBitmap(w, h, x, y, mode.Colors)
	err = s.result("open bitmap", code)
	s.mu.Unlock()
	if err != nil {
		return err
	}
	state := &bitmapState{door: &Door{s}, mode: mode, display: display}
	defer func() {
		s.mu.Lock()
		defer s.mu.Unlock()
		state.closed = true
		if !s.ended {
			display.Close()
		}
	}()
	return work(&Bitmap{state})
}

func (b *Bitmap) enter() (*session, error) {
	if b == nil || b.state == nil {
		return nil, ErrSessionEnded
	}
	s, err := b.state.door.enter()
	if err != nil {
		return nil, err
	}
	if b.state.closed {
		s.mu.Unlock()
		return nil, ErrSessionEnded
	}
	return s, nil
}

func (m BitmapMode) palette(frame *image.Paletted) ([][3]byte, error) {
	if frame == nil || frame.Rect.Size() != m.Size || len(frame.Palette) != m.Colors {
		return nil, ErrInvalidParameter
	}
	if frame.Stride < m.Size.X || uint64(frame.Stride) > math.MaxUint32 ||
		uint64(len(frame.Pix)) > math.MaxUint32 || len(frame.Pix) < m.Size.X ||
		m.Size.Y-1 > (len(frame.Pix)-m.Size.X)/frame.Stride {
		return nil, ErrInvalidParameter
	}
	palette := make([][3]byte, m.Colors)
	for i, c := range frame.Palette {
		if c == nil {
			return nil, ErrInvalidParameter
		}
		r, g, b, _ := c.RGBA()
		palette[i] = [3]byte{byte(r >> 8), byte(g >> 8), byte(b >> 8)}
	}
	return palette, nil
}

// Present displays a complete paletted image. The caller can immediately reuse it.
func (b *Bitmap) Present(frame *image.Paletted) error {
	s, err := b.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	palette, err := b.state.mode.palette(frame)
	if err != nil {
		return err
	}
	err = s.result("present bitmap", b.state.display.Present(frame.Pix, frame.Stride, palette))
	// A failed presentation has no native diagnostic for an invalid index.
	// Check only rejected frames, ignoring any padding between rows.
	if err != nil && !s.ended && len(palette) < 256 {
		for y := range frame.Rect.Dy() {
			start := y * frame.Stride
			for _, index := range frame.Pix[start : start+frame.Rect.Dx()] {
				if int(index) >= len(palette) {
					return ErrInvalidParameter
				}
			}
		}
	}
	return err
}

// SetPointerVisible changes the operator window's pointer visibility.
func (b *Bitmap) SetPointerVisible(visible bool) error {
	s, err := b.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	return s.result("bitmap pointer", b.state.display.Pointer(visible))
}

// BitmapEventKind distinguishes keyboard, pointer and window events.
type BitmapEventKind uint8

const (
	BitmapCharacter BitmapEventKind = iota
	BitmapExtendedKey
	BitmapMouseMove
	BitmapMouseButton
	BitmapMouseWheel
	BitmapClose
)

// MouseButtons is the set of currently pressed mouse buttons.
type MouseButtons uint8

const (
	MouseLeft MouseButtons = 1 << iota
	MouseMiddle
	MouseRight
	MouseX1
	MouseX2
)

// BitmapEvent uses logical pixels. A position of (-1,-1) is outside the image.
type BitmapEvent struct {
	Kind            BitmapEventKind
	Key             Key
	Position, Wheel image.Point
	Buttons         MouseButtons
}

// Wait returns false on timeout. WaitForever keeps servicing the session.
func (b *Bitmap) Wait(timeout time.Duration) (BitmapEvent, bool, error) {
	ms, err := waitMillis(timeout)
	if err != nil {
		return BitmapEvent{}, false, err
	}
	s, err := b.enter()
	if err != nil {
		return BitmapEvent{}, false, err
	}
	defer s.mu.Unlock()
	e, ok, code := b.state.display.Wait(ms)
	if err = s.result("bitmap input", code); err != nil || !ok {
		return BitmapEvent{}, false, err
	}
	event := BitmapEvent{Kind: BitmapEventKind(e.Kind), Position: image.Pt(e.X, e.Y), Wheel: image.Pt(e.DX, e.DY), Buttons: MouseButtons(e.Buttons)}
	switch event.Kind {
	case BitmapCharacter:
		event.Key.Rune = character(byte(e.Key))
	case BitmapExtendedKey:
		event.Key = extended(byte(e.Key))
	}
	return event, true, nil
}
