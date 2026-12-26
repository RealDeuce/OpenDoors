package native

/*
#include <OpenDoor.h>
#include "bridge.h"
*/
import "C"

import "math"

// SetInputPending reports a complete replay event to the Unix EOF check.
func SetInputPending(pending bool) {
	if pending {
		C.od_set_input_pending(1)
	} else {
		C.od_set_input_pending(0)
	}
}

const (
	Up       = C.OD_KEY_UP
	Down     = C.OD_KEY_DOWN
	Left     = C.OD_KEY_LEFT
	Right    = C.OD_KEY_RIGHT
	Home     = C.OD_KEY_HOME
	End      = C.OD_KEY_END
	PageUp   = C.OD_KEY_PGUP
	PageDown = C.OD_KEY_PGDN
	Insert   = C.OD_KEY_INSERT
	Delete   = C.OD_KEY_DELETE
	ShiftTab = C.OD_KEY_SHIFTTAB
	F1       = C.OD_KEY_F1
	F10      = C.OD_KEY_F10
	F11      = C.OD_KEY_F11
	F12      = C.OD_KEY_F12
)

type Sample struct {
	Arrival          uint64
	Byte             byte
	Extended, Remote bool
}

// Wait uses the native session clock. A finite deadline must be shared
// by every continuation byte and by V6's escape sequence translator.
type Wait struct {
	Arrival  *uint64
	seconds  C.DWORD
	fraction C.WORD
	timed    bool
}

const Forever = math.MaxUint32

func Deadline(ms uint32) (Wait, int) {
	if ms == 0 {
		return Wait{}, 0
	}
	if ms == Forever {
		return Wait{seconds: Forever}, 0
	}
	var seconds C.DWORD
	var fraction C.WORD
	C.odgo_begin()
	C.od_get_time(&seconds, &fraction)
	if code := C.odgo_result(); code != 0 {
		return Wait{}, int(code)
	}
	end := uint64(seconds)*1000 + uint64(fraction) + uint64(ms)
	if end/1000 > math.MaxUint32 {
		return Wait{}, Invalid
	}
	return Wait{seconds: C.DWORD(end / 1000), fraction: C.WORD(end % 1000), timed: true}, 0
}

// Expired checks the same absolute limit before consuming buffered bytes.
func (w Wait) Expired() (bool, int) {
	if !w.timed {
		return false, 0
	}
	ms, code := Elapsed()
	return ms >= uint64(w.seconds)*1000+uint64(w.fraction), code
}

func Local() bool { return C.odgo_is_local() != 0 }

func Input(wait Wait, raw bool) (Sample, bool, int) {
	mode := 0
	if raw {
		mode = 2
	}
	return InputMode(wait, mode)
}

func InputMode(wait Wait, mode int) (Sample, bool, int) {
	flags := [...]C.WORD{C.GETIN_RAWCTRL, C.GETIN_NORMAL, C.GETIN_RAW}[mode]
	if wait.Arrival == nil {
		if code := Flush(); code != 0 {
			return Sample{}, false, code
		}
	}
	var event C.tODInputEvent
	var ok C.BOOL
	C.odgo_begin()
	var seconds C.DWORD
	var ms C.WORD
	if wait.Arrival != nil {
		ok = C.od_poll_input(&event, flags, &seconds, &ms)
	} else if wait.timed {
		ok = C.od_get_input_until(&event, wait.seconds, wait.fraction, flags)
	} else {
		ok = C.od_get_input(&event, C.tODMilliSec(wait.seconds), flags)
	}
	if ok == 0 {
		return Sample{}, false, int(C.odgo_result())
	}
	if wait.Arrival == nil {
		C.od_get_input_time(&seconds, &ms)
	}
	return Sample{Arrival: uint64(seconds)*1000 + uint64(ms), Byte: byte(event.chKeyPress), Extended: event.EventType == C.EVENT_EXTENDED_KEY, Remote: event.bFromRemote != 0}, true, int(C.odgo_boolean(1))
}

func Pending() (bool, int) {
	pending := C.od_key_pending() != 0
	return pending, int(C.odgo_boolean(1))
}

func ClearInput() int {
	C.odgo_begin()
	C.od_clear_keybuffer()
	return int(C.odgo_result())
}

func ResetInactivity() int {
	C.odgo_begin()
	return int(C.odgo_boolean(C.int(C.od_reset_inactivity())))
}

func Sleep(ms uint32) int {
	C.od_sleep(C.tODMilliSec(ms))
	return int(C.odgo_boolean(1))
}
