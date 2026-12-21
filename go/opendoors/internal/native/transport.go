package native

/*
#include <OpenDoor.h>
#include "bridge.h"
*/
import "C"

import "unsafe"

func Send(p []byte, ms uint32) (int, bool, int) {
	if len(p) == 0 {
		return 0, false, 0
	}
	var sent C.INT
	C.odgo_begin()
	// od_send borrows this byte array only for the synchronous call.
	status := C.od_send(unsafe.Pointer(&p[0]), C.INT(len(p)), &sent, C.tODMilliSec(ms))
	timeout := status == C.OD_SEND_TIMEOUT
	ok := timeout || status == C.OD_SEND_OK && int(sent) == len(p)
	return int(sent), timeout, int(C.odgo_boolean(flag(ok)))
}

func Telnet() (receive, transmit, reported bool, code int) {
	var rx, tx, known C.BOOL
	C.odgo_begin()
	ok := C.od_get_telnet_binary(&rx, &tx, &known)
	return rx != 0, tx != 0, known != 0, int(C.odgo_boolean(C.int(ok)))
}

// The result is the previous setting. Only the diagnostic indicates failure.
func Unsolicited(enable bool) (bool, int) {
	C.odgo_begin()
	old := C.od_enable_unsolicited_output(C.BOOL(flag(enable)))
	return old != 0, int(C.odgo_result())
}
