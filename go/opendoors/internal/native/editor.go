package native

/*
#include <OpenDoor.h>
#include <stdlib.h>
#include "bridge.h"
void odgo_options(tODEditOptions *opts, int menu, int grow);
*/
import "C"
import "unsafe"

func Section(path, section string) int {
	p, q := C.CString(path), C.CString(section)
	defer C.free(unsafe.Pointer(p))
	defer C.free(unsafe.Pointer(q))
	C.odgo_begin()
	return int(C.odgo_boolean(C.int(C.od_send_file_section(p, q))))
}

func ListFiles(path string) int {
	p := C.CString(path)
	defer C.free(unsafe.Pointer(p))
	C.odgo_begin()
	return int(C.odgo_boolean(C.int(C.od_list_files(p))))
}

func Popup(title, items string, x, y, level int, cancel, pulldown, keep, destroy bool) (int, int) {
	var p, q *C.char
	if title != "" {
		p = C.CString(title)
		defer C.free(unsafe.Pointer(p))
	}
	if items != "" {
		q = C.CString(items)
		defer C.free(unsafe.Pointer(q))
	}
	flags := C.WORD(C.MENU_NORMAL)
	if cancel {
		flags |= C.MENU_ALLOW_CANCEL
	}
	if pulldown {
		flags |= C.MENU_PULLDOWN
	}
	if keep {
		flags |= C.MENU_KEEP
	}
	if destroy {
		flags |= C.MENU_DESTROY
	}
	C.odgo_begin()
	n := C.od_popup_menu(p, q, C.INT(x+1), C.INT(y+1), C.INT(level), flags)
	return int(n), int(C.odgo_boolean(flag(n != C.POPUP_ERROR)))
}

func Line(n int, low, high byte) (string, int) {
	buf := make([]byte, n+1)
	p := (*C.char)(unsafe.Pointer(&buf[0]))
	C.odgo_begin()
	C.od_input_str(p, C.INT(n), C.uchar(low), C.uchar(high))
	return C.GoString(p), int(C.odgo_boolean(1))
}

func EditField(text, format string, y, x int, normal, active, blank byte, flags uint16) (string, int, int) {
	buf := make([]byte, max(len(text), 80)+1)
	copy(buf, text)
	p := (*C.char)(unsafe.Pointer(&buf[0]))
	q := C.CString(format)
	defer C.free(unsafe.Pointer(q))
	if flags&(C.EDIT_FLAG_CP437|C.EDIT_FLAG_UNRESTRICTED) != 0 {
		_, _, _, _, utf8 := Terminal()
		C.od_set_input_utf8(C.BOOL(flag(utf8)))
		defer C.od_set_input_utf8(0)
	}
	C.odgo_begin()
	a := C.od_edit_str(p, q, C.INT(y+1), C.INT(x+1), C.BYTE(normal), C.BYTE(active), C.char(blank), C.WORD(flags))
	return C.GoString(p), int(a), int(C.odgo_boolean(flag(a != C.EDIT_RETURN_ERROR)))
}

// Only the serialized editor call installs this synchronous callback.
var editorMenu func() bool

//export odgo_menu
func odgo_menu() (result C.int) {
	result = C.EDIT_MENU_EXIT_EDITOR
	defer recoverHook()
	if editorMenu() {
		return C.EDIT_MENU_EXIT_EDITOR
	}
	return C.EDIT_MENU_DO_NOTHING
}

func Edit(text string, n, left, top, right, bottom, format int, grow, cp437 bool, menu func() bool) (string, int) {
	buf := C.calloc(C.size_t(n), 1)
	if buf == nil {
		return "", C.ERR_MEMORY
	}
	copy(unsafe.Slice((*byte)(buf), n), text)
	opts := C.tODEditOptions{nAreaLeft: C.INT(left), nAreaTop: C.INT(top), nAreaRight: C.INT(right), nAreaBottom: C.INT(bottom), TextFormat: C.tODEditTextFormat(format)}
	if cp437 {
		opts.dwEditFlags = C.EFLAG_CP437
		_, _, _, _, utf8 := Terminal()
		C.od_set_input_utf8(C.BOOL(flag(utf8)))
		defer C.od_set_input_utf8(0)
	}
	editorMenu = menu
	defer func() { editorMenu = nil }()
	C.odgo_options(&opts, flag(menu != nil), flag(grow))
	C.odgo_begin()
	result := C.od_multiline_edit((*C.char)(buf), C.UINT(n), &opts)
	if opts.pszFinalBuffer != nil {
		buf = unsafe.Pointer(opts.pszFinalBuffer)
	}
	defer C.free(buf)
	return C.GoString((*C.char)(buf)), int(C.odgo_boolean(flag(result == C.OD_MULTIEDIT_SUCCESS)))
}

func KeyByte(wait bool) (byte, int) {
	b := C.od_get_key(C.BOOL(flag(wait)))
	return byte(b), int(C.odgo_boolean(1))
}

func Choose(keys string) (byte, int) {
	p := C.CString(keys)
	defer C.free(unsafe.Pointer(p))
	b := C.od_get_answer(p)
	return byte(b), int(C.odgo_boolean(1))
}
