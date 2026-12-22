package native

/*
#include <OpenDoor.h>
#include <stdlib.h>
#include "bridge.h"
*/
import "C"
import (
	"sync"
	"sync/atomic"
	"unsafe"
)

func InCallback() bool { return C.odgo_in_callback() != 0 }

type Hooks struct {
	BeforeExit, AfterChat, BeforeShell, AfterShell, Kernel, Help, Configure, Usage func()
	BeforeChat, MissingFile                                                        func() bool
	LocalInput                                                                     func(uint16)
	TimeMessage                                                                    func(string)
	ConfigLine, Argument                                                           func(string, string)
	Flag                                                                           func(string) bool
	HotKeys                                                                        map[uint16]func()
	Personalities                                                                  []func(byte)
	DefaultDraw                                                                    func(byte)
}

// One immutable set per process. GUI callbacks can originate on a UI thread.
var active atomic.Pointer[Hooks]
var hookPanic struct {
	sync.Mutex
	value any
}

func recoverHook() {
	if value := recover(); value != nil {
		hookPanic.Lock()
		if hookPanic.value == nil {
			hookPanic.value = value
		}
		hookPanic.Unlock()
	}
}

func CheckHooks() {
	active.Store(nil)
	hookPanic.Lock()
	value := hookPanic.value
	hookPanic.value = nil
	hookPanic.Unlock()
	if value != nil {
		panic(value)
	}
}

//export odgo_hook
func odgo_hook(kind, value C.int, first, second *C.char) C.int {
	defer recoverHook()
	h := active.Load()
	if h == nil {
		return 0
	}
	switch kind {
	case C.HOOK_EXIT:
		h.BeforeExit()
	case C.HOOK_CHAT:
		return flag(h.BeforeChat())
	case C.HOOK_CHAT_END:
		h.AfterChat()
	case C.HOOK_TIME:
		h.TimeMessage(C.GoString(first))
	case C.HOOK_SHELL:
		h.BeforeShell()
	case C.HOOK_SHELL_END:
		h.AfterShell()
	case C.HOOK_KERNEL:
		h.Kernel()
	case C.HOOK_KEY:
		h.LocalInput(uint16(value))
	case C.HOOK_HELP:
		h.Help()
	case C.HOOK_CONFIG:
		h.Configure()
	case C.HOOK_MISSING:
		return flag(h.MissingFile())
	case C.HOOK_LINE:
		h.ConfigLine(C.GoString(first), C.GoString(second))
	case C.HOOK_FLAG:
		return flag(h.Flag(C.GoString(first)))
	case C.HOOK_ARGUMENT:
		h.Argument(C.GoString(first), C.GoString(second))
	case C.HOOK_USAGE:
		h.Usage()
	case C.HOOK_HOT:
		if fn := h.HotKeys[uint16(value)]; fn != nil {
			fn()
		}
	case C.HOOK_PERSONALITY:
		if value>>8 == 7 {
			h.DefaultDraw(byte(value))
		} else {
			h.Personalities[value>>8](byte(value))
		}
	}
	return 0
}

func Install(h Hooks, config, multiple bool, personality byte, logEnabled bool) {
	active.Store(&h)
	var mask C.uint
	for kind, present := range map[uint]bool{
		C.HOOK_EXIT: h.BeforeExit != nil, C.HOOK_CHAT: h.BeforeChat != nil, C.HOOK_CHAT_END: h.AfterChat != nil,
		C.HOOK_TIME: h.TimeMessage != nil, C.HOOK_SHELL: h.BeforeShell != nil, C.HOOK_SHELL_END: h.AfterShell != nil,
		C.HOOK_KERNEL: h.Kernel != nil, C.HOOK_KEY: h.LocalInput != nil, C.HOOK_HELP: h.Help != nil, C.HOOK_CONFIG: h.Configure != nil,
		C.HOOK_MISSING: h.MissingFile != nil, C.HOOK_LINE: h.ConfigLine != nil, C.HOOK_FLAG: h.Flag != nil,
		C.HOOK_ARGUMENT: h.Argument != nil, C.HOOK_USAGE: h.Usage != nil,
	} {
		if present {
			mask |= 1 << kind
		}
	}
	if h.DefaultDraw != nil {
		personality = 6
	}
	C.odgo_hooks(mask, flag(config), flag(multiple), C.int(personality), flag(logEnabled))
}

func AddHotKey(key uint16) int { return int(C.odgo_hotkey(C.int(key))) }

func AddPersonality(slot int, name string, top, bottom byte) int {
	s := C.CString(name)
	defer C.free(unsafe.Pointer(s))
	return int(C.odgo_personality(C.int(slot), s, C.int(top)+1, C.int(bottom)+1))
}

func SetPort(port byte) int {
	C.odgo_begin()
	return int(C.odgo_boolean(C.int(C.od_set_port(C.INT(port)))))
}
