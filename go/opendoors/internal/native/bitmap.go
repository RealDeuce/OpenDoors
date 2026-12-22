package native

/*
#include <OpenDoor.h>
#include "bridge.h"

static int present(tODBitmap *b, BYTE *data, DWORD length, DWORD stride, tODBitmapColor *colors) {
    tODBitmapFrame frame = {data, length, stride, colors};
    return od_local_bitmap_present(b, &frame);
}
typedef struct { int kind, key, x, y, dx, dy; unsigned buttons; } bitmap_event;
static int wait_bitmap(tODBitmap *b, tODMilliSec ms, bitmap_event *out) {
    tODBitmapEvent e;
    int result = od_local_bitmap_wait(b, &e, ms);
    if (result == OD_BITMAP_OK) {
        out->kind = e.type;
        if (e.type == OD_BITMAP_CHARACTER || e.type == OD_BITMAP_EXTENDED_KEY)
            out->key = e.data.key;
        else if (e.type != OD_BITMAP_CLOSE) {
            out->x = e.data.mouse.x;
            out->y = e.data.mouse.y;
            out->dx = e.data.mouse.wheel_x;
            out->dy = e.data.mouse.wheel_y;
            out->buttons = e.data.mouse.buttons;
        }
    }
    return result;
}
*/
import "C"
import "unsafe"

type Bitmap struct{ handle *C.tODBitmap }
type BitmapEvent struct{ Kind, Key, X, Y, DX, DY, Buttons int }

func bitmapResult(result C.int) int {
	if result == C.OD_BITMAP_UNAVAILABLE {
		return Unsupported
	}
	return int(C.odgo_boolean(flag(result == C.OD_BITMAP_OK || result == C.OD_BITMAP_TIMEOUT)))
}

func OpenBitmap(w, h, aw, ah, colors int) (Bitmap, int) {
	mode := C.tODBitmapMode{width: C.uint(w), height: C.uint(h), aspect_width: C.uint(aw), aspect_height: C.uint(ah), pixel_format: C.OD_BITMAP_INDEX8, palette_size: C.uint(colors)}
	var b Bitmap
	C.odgo_begin()
	rc := C.od_local_bitmap_open(&mode, &b.handle)
	return b, bitmapResult(rc)
}

func (b Bitmap) Present(data []byte, stride int, colors [][3]byte) int {
	palette := make([]C.tODBitmapColor, len(colors))
	for i, c := range colors {
		palette[i] = C.tODBitmapColor{red: C.BYTE(c[0]), green: C.BYTE(c[1]), blue: C.BYTE(c[2])}
	}
	C.odgo_begin()
	return bitmapResult(C.present(b.handle, (*C.BYTE)(unsafe.Pointer(&data[0])), C.DWORD(len(data)), C.DWORD(stride), &palette[0]))
}

func (b Bitmap) Wait(ms uint32) (BitmapEvent, bool, int) {
	var e C.bitmap_event
	C.odgo_begin()
	r := C.wait_bitmap(b.handle, C.tODMilliSec(ms), &e)
	return BitmapEvent{int(e.kind), int(e.key), int(e.x), int(e.y), int(e.dx), int(e.dy), int(e.buttons)}, r == C.OD_BITMAP_OK, bitmapResult(r)
}

func (b Bitmap) Pointer(visible bool) int {
	C.odgo_begin()
	return bitmapResult(C.od_local_bitmap_set_pointer_visible(b.handle, C.BOOL(flag(visible))))
}

func (b Bitmap) Close() { C.od_local_bitmap_close(b.handle) }
