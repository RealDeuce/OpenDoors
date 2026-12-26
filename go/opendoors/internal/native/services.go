package native

/*
#include <OpenDoor.h>
#include <stdlib.h>
#include "bridge.h"
*/
import "C"

import (
	"runtime"
	"unicode/utf16"
	"unsafe"
)

const (
	ChatStart   = C.OD_GO_CHAT_START
	ChatEnd     = C.OD_GO_CHAT_END
	TimeMessage = C.OD_GO_TIME
	Lost        = C.OD_GO_LOST
	Ending      = C.OD_GO_EXIT
)

type Notice struct {
	Kind    int
	Message string
}

func Drain() ([]Notice, uint32) {
	var batch C.odgo_batch
	C.odgo_drain(&batch)
	notices := make([]Notice, batch.count)
	for i := range notices {
		entry := &batch.entries[i]
		notices[i] = Notice{Kind: int(entry.kind), Message: C.GoString(&entry.message[0])}
	}
	return notices, uint32(batch.dropped)
}

func Request(name string) int {
	arg := C.CString(name)
	defer C.free(unsafe.Pointer(arg))
	C.odgo_begin()
	return int(C.odgo_boolean(C.int(C.od_reserve_request(arg))))
}

func Acquire(wait Wait) (bool, int) {
	C.odgo_begin()
	var result C.tODReserveResult
	if wait.timed {
		result = C.od_reserve_wait_until(wait.seconds, wait.fraction)
	} else {
		result = C.od_reserve_wait(C.tODMilliSec(wait.seconds))
	}
	return result == C.OD_RESERVE_ACQUIRED, int(C.odgo_boolean(flag(result != C.OD_RESERVE_ERROR)))
}

func Release() int {
	C.odgo_begin()
	return int(C.odgo_boolean(C.int(C.od_reserve_end())))
}

func Log(message string) int {
	arg := C.CString(message)
	defer C.free(unsafe.Pointer(arg))
	C.odgo_begin()
	return int(C.odgo_boolean(C.int(C.od_log_write(arg))))
}

func Menu(path, choices string, wait bool) (byte, int) {
	file, keys := C.CString(path), C.CString(choices)
	defer C.free(unsafe.Pointer(file))
	defer C.free(unsafe.Pointer(keys))
	C.odgo_begin()
	key := C.od_hotkey_menu(file, keys, C.BOOL(flag(wait)))
	code := C.odgo_boolean(flag(key != 0))
	if !wait && key == 0 {
		code = C.odgo_result()
	}
	if code == C.ERR_FILEOPEN {
		return 0, 0
	}
	return byte(key), int(code)
}

func IsStreamSocket(handle uintptr) bool {
	return C.od_is_stream_socket(C.DWORD_PTR(handle)) != 0
}

func CanPage() bool { return C.od_can_page() != 0 }

func Page() int {
	C.od_page()
	return int(C.odgo_boolean(1))
}

// FileTicket is independent of the owner thread and the terminal session.
type FileTicket struct{ ptr *C.tODFileLock }

func LockFile(path string, shared bool, ms uint32, native bool) (FileTicket, bool, string, uint32) {
	var p *C.tODPathChar
	if runtime.GOOS == "windows" {
		wide := utf16.Encode([]rune(path + "\x00"))
		p = (*C.tODPathChar)(unsafe.Pointer(&wide[0]))
	} else {
		bytes := []byte(path + "\x00")
		p = (*C.tODPathChar)(unsafe.Pointer(&bytes[0]))
	}
	strategy := C.INT(C.OD_LOCK_PORTABLE)
	if native {
		strategy = C.OD_LOCK_NATIVE
	}
	var reason C.tODLockError
	var ticket FileTicket
	status := C.od_lock_file_ex(p, C.BOOL(flag(shared)), C.tODMilliSec(ms), strategy, &ticket.ptr, &reason)
	return ticket, status == C.OD_RESERVE_PENDING, C.GoString(reason.operation), uint32(reason.code)
}

func (t FileTicket) Valid() bool { return t.ptr != nil }

func (t FileTicket) Release() bool { return C.od_unlock_file(t.ptr) != 0 }

// Editor is a console acquired before door initialization.
type Editor struct{ ptr *C.tODTerminal }

func OpenEditor() Editor     { return Editor{C.od_terminal_open()} }
func (t Editor) Valid() bool { return t.ptr != nil }
func (t Editor) Size() (int, int, bool) {
	var w, h C.WORD
	ok := C.od_terminal_size(t.ptr, &w, &h) != 0
	return int(w), int(h), ok
}
func (t Editor) Close() bool { return C.od_terminal_close(t.ptr) != 0 }
func (t Editor) Poll() (rune, bool, int) {
	var k C.DWORD
	var extended C.BOOL
	rc := C.od_terminal_poll(t.ptr, &k, &extended)
	return rune(k), extended != 0, int(rc)
}
