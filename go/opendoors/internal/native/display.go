package native

/*
#include <stdlib.h>
#include <OpenDoor.h>
#include "bridge.h"
*/
import "C"

import "unsafe"

const (
	NoANSI      = C.ERR_NOGRAPHICS
	NoRemote    = C.ERR_NOREMOTE
	Unsupported = C.ERR_UNSUPPORTED
	Parameter   = C.ERR_PARAMETER
)

// V6 display calls have no delivery confirmation. Check for a nested
// shutdown without treating a diagnostic from kernel work as a short send.
func Display(data []byte, echo bool) int {
	if !echo && C.odgo_is_local() != 0 {
		return NoRemote
	}
	if len(data) > 0 {
		C.od_disp((*C.char)(unsafe.Pointer(&data[0])), C.INT(len(data)), C.BOOL(flag(echo)))
	}
	return int(C.odgo_boolean(1))
}

func FitText(data []byte, cells int, replacement byte) []byte {
	if len(data) == 0 || cells <= 0 {
		return nil
	}
	p := (*C.char)(unsafe.Pointer(&data[0]))
	for _, b := range data {
		if b >= 128 {
			n := C.od_fit_utf8(p, C.size_t(len(data)), C.size_t(cells), C.BYTE(replacement))
			return data[:n]
		}
	}
	n := C.od_fit_text(p, C.size_t(len(data)), C.size_t(cells))
	return data[:n]
}

func FinishPage(after bool) int {
	p := C.tODPager{after_cr: C.BYTE(flag(after))}
	return int(C.odgo_boolean(C.int(C.od_finish_page(&p))))
}

func PageChunk(rows, lines uint16, after bool, data []byte) (int, uint16, bool, int) {
	p := C.tODPager{rows: C.WORD(rows), lines: C.WORD(lines), after_cr: C.BYTE(flag(after))}
	n := C.od_page_chunk(&p, (*C.char)(unsafe.Pointer(unsafe.SliceData(data))), C.INT(len(data)))
	return int(n), uint16(p.lines), p.after_cr != 0, int(C.odgo_boolean(flag(n >= 0)))
}

func PrintBatch(data [][]byte, colors []byte) int {
	runs := make([]C.tODLiteralRun, len(data))
	for i, b := range data {
		if len(b) > 0 {
			runs[i].data = (*C.char)(C.CBytes(b))
			runs[i].size = C.INT(len(b))
			runs[i].attribute = C.BYTE(colors[i])
		}
	}
	ok := C.od_print_batch(unsafe.SliceData(runs), C.INT(len(runs)))
	for _, run := range runs {
		C.free(unsafe.Pointer(run.data))
	}
	return int(C.odgo_boolean(C.int(ok)))
}

func Literal(data []byte, attr byte) int {
	if len(data) > 0 {
		C.od_write_literal((*C.char)(unsafe.Pointer(&data[0])), C.INT(len(data)), C.INT(attr))
	}
	return int(C.odgo_boolean(1))
}

func PhysicalSize() (int, int, bool) {
	var w, h C.WORD
	ok := C.od_physical_size(&w, &h)
	return int(w), int(h), ok != 0
}

func ScreenGeneration() (uint32, uint32) {
	return uint32(C.od_screen_generation(0)), uint32(C.od_screen_generation(1))
}

func Geometry() (cols, rows, page int, x, y, p byte, code int) {
	var g C.tODGeometry
	ok := C.od_get_geometry(&g)
	return int(g.columns), int(g.rows), int(g.page_length), byte(g.column_source), byte(g.row_source), byte(g.page_source), int(C.odgo_boolean(C.int(ok)))
}

func SupportsColor() bool  { return C.od_supports_color() != 0 }
func SupportsCursor() bool { return C.od_supports_cursor() != 0 }

func Flush() int { return int(C.odgo_flush()) }

func Emulate(data []byte, echo bool) int {
	stream := C.CString(string(data))
	defer C.free(unsafe.Pointer(stream))
	C.od_disp_emu(stream, C.BOOL(flag(echo)))
	return int(C.odgo_boolean(1))
}

func SendFile(path string) int {
	name := C.CString(path)
	defer C.free(unsafe.Pointer(name))
	C.odgo_begin()
	return int(C.odgo_boolean(C.int(C.od_send_file(name))))
}

func SetColor(fg, bg byte) int {
	C.odgo_begin()
	C.od_set_color(C.INT(fg), C.INT(bg))
	return int(C.odgo_result())
}

func SetAttribute(attr byte) int {
	C.odgo_begin()
	C.od_set_attrib(C.INT(attr))
	return int(C.odgo_result())
}

func ClearScreen() int {
	C.odgo_begin()
	C.od_clr_scr()
	return int(C.odgo_result())
}

func ClearLine() int {
	C.odgo_begin()
	C.od_clr_line()
	return int(C.odgo_result())
}

func SetCursor(row, col int) int {
	C.odgo_begin()
	C.od_set_cursor(C.INT(row+1), C.INT(col+1))
	return int(C.odgo_result())
}

func TrySetCursor(row, col int) (bool, int) {
	C.odgo_begin()
	placed := C.od_try_set_cursor(C.INT(row+1), C.INT(col+1))
	return placed != 0, int(C.odgo_result())
}

func Cursor() (row, col, code int) {
	var r, c C.INT
	C.odgo_begin()
	C.od_get_cursor(&r, &c)
	return int(r) - 1, int(c) - 1, int(C.odgo_result())
}

func Cell(row, col int) (ch, attr byte, code int) {
	var data [2]byte
	y, x := C.INT(row+1), C.INT(col+1)
	C.odgo_begin()
	ok := C.od_gettext(x, y, x, y, unsafe.Pointer(&data[0]))
	return data[0], data[1], int(C.odgo_boolean(C.int(ok)))
}

func DrawBox(left, top, right, bottom int) int {
	if left >= right || top >= bottom || right >= 80 || bottom >= 25 {
		return Invalid
	}
	// The native box check does not account for a smaller active window.
	if _, _, code := Cell(bottom, right); code != 0 {
		return code
	}
	C.odgo_begin()
	ok := C.od_draw_box(C.BYTE(left+1), C.BYTE(top+1), C.BYTE(right+1), C.BYTE(bottom+1))
	return int(C.odgo_boolean(C.int(ok)))
}

func Scroll(left, top, right, bottom, distance int, noClear bool) int {
	flags := C.WORD(C.SCROLL_NORMAL)
	if noClear {
		flags = C.SCROLL_NO_CLEAR
	}
	C.odgo_begin()
	ok := C.od_scroll(C.INT(left+1), C.INT(top+1), C.INT(right+1), C.INT(bottom+1), C.INT(distance), flags)
	return int(C.odgo_boolean(C.int(ok)))
}

type Snapshot struct {
	cols, rows int
	data       []byte
}

func ScreenSize() (int, int) {
	C.odgo_begin()
	n := C.od_save_screen_size()
	return int(n), int(C.odgo_boolean(flag(n != 0)))
}

func SaveScreen() (Snapshot, int) {
	cols, rows, _, _, _ := Terminal()
	n, code := ScreenSize()
	if code != 0 {
		return Snapshot{}, code
	}
	if n <= 0 {
		return Snapshot{}, Invalid
	}
	buf := make([]byte, n)
	C.odgo_begin()
	ok := C.od_save_screen_ex(unsafe.Pointer(&buf[0]), C.DWORD(n))
	return Snapshot{cols, rows, buf}, int(C.odgo_boolean(C.int(ok)))
}

func RestoreScreen(saved Snapshot) int {
	cols, rows, _, _, _ := Terminal()
	if saved.cols != cols || saved.rows != rows {
		return Invalid
	}
	n, code := ScreenSize()
	if code != 0 {
		return code
	}
	if n <= 0 || n != len(saved.data) {
		return Invalid
	}
	C.odgo_begin()
	ok := C.od_restore_screen_ex(unsafe.Pointer(&saved.data[0]), C.DWORD(n))
	return int(C.odgo_boolean(C.int(ok)))
}

type Canvas struct{ ptr *C.tODCanvas }

func NewCanvas(w, h int) Canvas         { return Canvas{C.od_canvas_create(C.WORD(w), C.WORD(h))} }
func (c Canvas) Valid() bool            { return c.ptr != nil }
func (c Canvas) Close()                 { C.od_canvas_free(c.ptr) }
func (c Canvas) Invalidate(remote bool) { C.od_canvas_invalidate(c.ptr, C.BOOL(flag(remote))) }
func (c Canvas) Put(x, y int, ch rune, width, attr, fg, bg byte) bool {
	g := C.tODGlyph{scalar: C.DWORD(ch), width: C.BYTE(width), attribute: C.BYTE(attr), foreground: C.BYTE(fg), background: C.BYTE(bg)}
	return C.od_canvas_put(c.ptr, C.WORD(x), C.WORD(y), &g) != 0
}
func canvasFlags(remote, utf8, indexed, wide bool) C.WORD {
	var flags C.WORD
	if remote {
		flags |= C.OD_CANVAS_REMOTE
	}
	if utf8 {
		flags |= C.OD_CANVAS_UTF8
	}
	if indexed {
		flags |= C.OD_CANVAS_INDEXED
	}
	if wide {
		flags |= C.OD_CANVAS_WIDE
	}
	return flags
}

func (c Canvas) Capabilities(t Editor, remote, utf8, indexed, wide bool) (unicode, palette, spans, bmp, ok bool) {
	f := C.od_canvas_capabilities(c.ptr, t.ptr, canvasFlags(remote, utf8, indexed, wide))
	return f&(C.OD_CANVAS_UTF8|C.OD_CANVAS_BMP_ONLY) != 0, f&C.OD_CANVAS_INDEXED != 0,
		f&C.OD_CANVAS_WIDE != 0, f&C.OD_CANVAS_BMP_ONLY != 0, f&C.OD_CANVAS_AVAILABLE != 0
}

func (c Canvas) Present(t Editor, remote, utf8, indexed, wide bool, left, top int) int {
	flags := canvasFlags(remote, utf8, indexed, wide)
	var ok C.BOOL
	if left == 0 && top == 0 {
		ok = C.od_canvas_present(c.ptr, t.ptr, flags)
	} else {
		ok = C.od_canvas_present_at(c.ptr, t.ptr, flags, C.WORD(left), C.WORD(top))
	}
	if t.Valid() {
		if ok == 0 {
			return Unsupported
		}
		return 0
	}
	return int(C.odgo_boolean(C.int(ok)))
}
