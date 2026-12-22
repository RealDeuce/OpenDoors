package native

/*
#include <stdlib.h>
#include <OpenDoor.h>
#include "bridge.h"
static void markup(const char *text) { od_printf("%s", text); }
*/
import "C"
import "unsafe"

func Cells(left, top, right, bottom int, data []byte, write bool) int {
	x, y, r, b := C.INT(left+1), C.INT(top+1), C.INT(right+1), C.INT(bottom+1)
	C.odgo_begin()
	var ok C.BOOL
	if write {
		ok = C.od_puttext(x, y, r, b, unsafe.Pointer(&data[0]))
	} else {
		ok = C.od_gettext(x, y, r, b, unsafe.Pointer(&data[0]))
	}
	return int(C.odgo_boolean(C.int(ok)))
}

type LocalScreen [4004]byte

func SaveLocal(buf *LocalScreen) int {
	C.odgo_begin()
	return int(C.odgo_boolean(C.int(C.od_save_screen(unsafe.Pointer(buf)))))
}

func RestoreLocal(buf *LocalScreen) int {
	C.odgo_begin()
	return int(C.odgo_boolean(C.int(C.od_restore_screen(unsafe.Pointer(buf)))))
}

type Window struct{ handle unsafe.Pointer }

func OpenWindow(left, top, right, bottom int, title string, border, heading, inside byte) (Window, int) {
	name := C.CString(title)
	defer C.free(unsafe.Pointer(name))
	C.odgo_begin()
	p := C.od_window_create(C.INT(left+1), C.INT(top+1), C.INT(right+1), C.INT(bottom+1), name, C.BYTE(border), C.BYTE(heading), C.BYTE(inside), 0)
	return Window{p}, int(C.odgo_boolean(flag(p != nil)))
}

func (w Window) Close(ended bool) int {
	if ended {
		C.free(w.handle)
		return 0
	}
	C.odgo_begin()
	return int(C.odgo_boolean(C.int(C.od_window_remove(w.handle))))
}

func ParseAttribute(text string) (byte, int) {
	p := C.CString(text)
	defer C.free(unsafe.Pointer(p))
	C.odgo_begin()
	a := C.od_color_config(p)
	return byte(a), int(C.odgo_result())
}

func Markup(text string) int {
	p := C.CString(text)
	defer C.free(unsafe.Pointer(p))
	C.odgo_begin()
	C.markup(p)
	return int(C.odgo_result())
}

func Repeat(ch byte, n int) int {
	for n > 0 {
		size := min(n, 255)
		C.od_repeat(C.char(ch), C.BYTE(size))
		if code := C.odgo_boolean(1); code != 0 {
			return int(code)
		}
		n -= size
	}
	return 0
}
