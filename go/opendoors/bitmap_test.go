package opendoors_test

import (
	"errors"
	"image"
	"image/color"
	"os"
	"testing"
	"time"

	od "github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

// Run in a separate process with a window-capable SDK on a private display.
func TestBitmapWindow(t *testing.T) {
	if os.Getenv("OD_GO_BITMAP_TEST") != "1" {
		t.Skip("requires a local bitmap backend")
	}
	t.Chdir(t.TempDir())
	cfg := od.Config{Local: true}
	setup := od.Setup{BeforeInit: func(s *od.Settings) error { s.Options.Disabled |= od.DisableNamePrompt; return nil }}
	must(t, cfg.RunWith(setup, func(d *od.Door) error {
		mode := od.BitmapMode{Size: image.Pt(32, 24), Aspect: image.Pt(4, 3), Colors: 2}
		var stale od.Bitmap
		for range 2 {
			must(t, d.WithBitmap(mode, func(b *od.Bitmap) error {
				if !errors.Is(stale.SetPointerVisible(false), od.ErrSessionEnded) {
					t.Fatal("stale handle")
				}
				stale = *b
				img := image.NewPaletted(image.Rect(0, 0, 34, 26), color.Palette{color.Black, color.White})
				frame := img.SubImage(image.Rect(1, 1, 33, 25)).(*image.Paletted)
				frame.Pix[0] = 1
				must(t, b.Present(frame))
				must(t, b.SetPointerVisible(false))
				must(t, b.SetPointerVisible(true))
				_, _, err := b.Wait(5 * time.Millisecond)
				must(t, err)
				frame.Pix[0] = 2
				if err := b.Present(frame); !errors.Is(err, od.ErrInvalidParameter) {
					t.Fatal("palette index", err)
				}
				frame.Pix = frame.Pix[:3]
				if err := b.Present(frame); !errors.Is(err, od.ErrInvalidParameter) {
					t.Fatal("short frame", err)
				}
				return nil
			}))
		}
		return nil
	}))
}
