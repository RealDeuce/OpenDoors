package native

/*
#include <OpenDoor.h>
#include <stdlib.h>
#include "bridge.h"
*/
import "C"

import "unsafe"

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

func Page() int {
	C.od_page()
	return int(C.odgo_boolean(1))
}
