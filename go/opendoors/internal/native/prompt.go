package native

/*
#include <OpenDoor.h>
#include <stdlib.h>
#include "bridge.h"
*/
import "C"

import (
	"bytes"
	"unsafe"
)

const (
	ReadPage      = C.OD_READ_PAGE
	ReadOK        = C.OD_READ_OK
	ReadInvalid   = C.OD_READ_INVALID
	ReadTimeout   = C.OD_READ_TIMEOUT
	ReadCancelled = C.OD_READ_CANCELLED
)

type PromptOptions struct {
	Echo, Newline, NoEdit, UTF8  bool
	Discard, Controls, CP437Only bool
	Mask                         byte
	Cancel                       rune
	Default                      rune
	AfterCR                      [2]bool
	End                          Wait
}

func (options PromptOptions) native() C.tODReadOptions {
	var o C.tODReadOptions
	if options.Echo {
		o.flags |= C.OD_READ_ECHO
	}
	if options.Newline {
		o.flags |= C.OD_READ_NEWLINE
	}
	if options.NoEdit {
		o.flags |= C.OD_READ_NO_EDIT
	}
	if options.Discard {
		o.flags |= C.OD_READ_DISCARD
	}
	if options.CP437Only {
		o.flags |= C.OD_READ_CP437_ONLY
	}
	if options.Controls {
		o.flags |= C.OD_READ_CONTROLS
	}
	if options.UTF8 {
		o.flags |= C.OD_READ_UTF8
	}
	if options.AfterCR[0] {
		o.flags |= C.OD_READ_LOCAL_CR
	}
	if options.AfterCR[1] {
		o.flags |= C.OD_READ_REMOTE_CR
	}
	o.mask, o.cancel = C.BYTE(options.Mask), C.DWORD(options.Cancel)
	if options.Default != 0 {
		o.flags |= C.OD_READ_DEFAULT
		o.default_value = C.INT32(options.Default)
	}
	if options.End.timed {
		o.flags |= C.OD_READ_DEADLINE
		o.seconds, o.milliseconds = options.End.seconds, options.End.fraction
	}
	return o
}

func Pause(text string, enterOnly bool, options PromptOptions, newline bool, attribute *byte) (rune, int, int) {
	o := options.native()
	if !newline {
		o.flags |= C.OD_PAUSE_INLINE
	}
	if attribute != nil {
		o.flags |= C.OD_PAUSE_ATTRIBUTE
		o.mask = C.BYTE(*attribute)
	}
	var key C.DWORD
	var msg *C.char
	if text != "" {
		msg = C.CString(text)
		defer C.free(unsafe.Pointer(msg))
	}
	if code := Flush(); code != 0 {
		return 0, 0, code
	}
	_, _, _, _, utf := Terminal()
	C.odgo_begin()
	C.od_set_input_utf8(C.BOOL(flag(utf)))
	status := C.od_pause(&key, msg, C.BOOL(flag(enterOnly)), &o)
	C.od_set_input_utf8(0)
	return rune(key), int(status), int(C.odgo_boolean(flag(status != C.OD_READ_ERROR)))
}

func SelectPage(text []string, first, total uint32, size uint16, label, prompt byte, options PromptOptions) (uint32, int, int) {
	o := options.native()
	n := len(text) - 3
	ptrs := make([]*C.char, len(text))
	for i, v := range text {
		if i < n || v != "" {
			ptrs[i] = C.CString(v)
			defer C.free(unsafe.Pointer(ptrs[i]))
		}
	}
	page := C.tODChoicePage{first: C.DWORD(first), total: C.DWORD(total), size: C.WORD(size),
		label_attribute: C.BYTE(label), prompt_attribute: C.BYTE(prompt),
		previous: ptrs[n], next: ptrs[n+1], quit: ptrs[n+2]}
	var index C.DWORD
	if code := Flush(); code != 0 {
		return 0, 0, code
	}
	_, _, _, _, utf := Terminal()
	C.odgo_begin()
	C.od_set_input_utf8(C.BOOL(flag(utf)))
	status := C.od_select_page(&index, &ptrs[0], C.WORD(n), &page, &o)
	C.od_set_input_utf8(0)
	return uint32(index), int(status), int(C.odgo_boolean(flag(status != C.OD_READ_ERROR)))
}

func Select(labels []string, pageSize int, options PromptOptions) (int, int, int) {
	o := options.native()
	var index C.WORD
	items := make([]*C.char, len(labels))
	for i, label := range labels {
		items[i] = C.CString(label)
	}
	defer func() {
		for _, item := range items {
			C.free(unsafe.Pointer(item))
		}
	}()
	if code := Flush(); code != 0 {
		return 0, 0, code
	}
	_, _, _, _, utf := Terminal()
	C.odgo_begin()
	C.od_set_input_utf8(C.BOOL(flag(utf)))
	status := C.od_select(&index, &items[0], C.WORD(len(items)), C.WORD(pageSize), &o)
	C.od_set_input_utf8(0)
	return int(index), int(status), int(C.odgo_boolean(flag(status != C.OD_READ_ERROR)))
}

func Integer(minimum, maximum int32, fallback *int32, invalid *string, options PromptOptions, attr int) (int32, int, int) {
	o := options.native()
	if fallback != nil {
		o.flags |= C.OD_READ_DEFAULT
		o.default_value = C.INT32(*fallback)
	}
	var value C.INT32
	var msg *C.char
	if invalid != nil {
		msg = C.CString(*invalid)
		defer C.free(unsafe.Pointer(msg))
	}
	if code := Flush(); code != 0 {
		return 0, 0, code
	}
	_, _, _, _, utf := Terminal()
	C.odgo_begin()
	C.od_set_input_utf8(C.BOOL(flag(utf)))
	var status C.INT
	if attr < 0 {
		status = C.od_read_integer(&value, C.INT32(minimum), C.INT32(maximum), msg, &o)
	} else {
		status = C.od_read_integer_styled(&value, C.INT32(minimum), C.INT32(maximum), msg, &o, C.INT(attr))
	}
	C.od_set_input_utf8(0)
	if status == C.OD_READ_ERROR {
		return 0, 0, int(C.odgo_boolean(0))
	}
	return int32(value), int(status), int(C.odgo_boolean(1))
}

func Prompt(capacity int, choices *string, options PromptOptions) ([]byte, int, int) {
	o := options.native()
	var keys *C.char
	if choices != nil {
		keys = C.CString(*choices)
		defer C.free(unsafe.Pointer(keys))
	}
	buf := make([]byte, capacity+1)
	out := (*C.char)(unsafe.Pointer(&buf[0]))
	if code := Flush(); code != 0 {
		return nil, 0, code
	}
	_, _, _, _, utf := Terminal()
	C.odgo_begin()
	C.od_set_input_utf8(C.BOOL(flag(utf)))
	status := C.od_read_prompt(out, C.WORD(len(buf)), keys, &o)
	C.od_set_input_utf8(0)
	if status == C.OD_READ_ERROR {
		return nil, 0, int(C.odgo_boolean(0))
	}
	return buf[:bytes.IndexByte(buf, 0)], int(status), int(C.odgo_boolean(1))
}
