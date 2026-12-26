// Package native provides serialized calls into OpenDoors.
// The caller pins the owner and guards session lifetime.
package native

// #include <OpenDoor.h>
// #include <stdlib.h>
// #include "bridge.h"
import "C"

import (
	"runtime"
	"syscall"
	"unsafe"
)

const (
	APIRevision       = C.OD_API_REVISION
	ReasonExplicit    = C.OD_EXIT_EXPLICIT
	ReasonCarrierLost = C.OD_EXIT_CARRIER_LOST
	ReasonHangup      = C.OD_EXIT_HANGUP
	ReasonTimeExpired = C.OD_EXIT_TIME_EXPIRED
	ReasonInactivity  = C.OD_EXIT_INACTIVITY
	ReasonReturnToBBS = C.OD_EXIT_RETURN_TO_BBS
	ReasonDoorLimit   = C.OD_EXIT_DOOR_LIMIT
)

// ExitInfo is called by the owner from the native before-exit hook.
func ExitInfo() (uint8, int32, bool, int16, bool, bool) {
	info := C.od_get_exit_info()
	return uint8(info.reason), int32(info.errorlevel), info.hangup != 0,
		int16(info.minutes_remaining), info.ansi != 0, info.rip != 0
}

const (
	WritebackOK    = C.OD_WRITEBACK_OK
	WritebackStale = C.OD_WRITEBACK_STALE
	WritebackIO    = C.OD_WRITEBACK_IO
)

func WritebackInfo() (int, int, string, int) {
	var path *C.char
	var issue, reason C.INT
	code := C.od_get_writeback_info(&path, &issue, &reason)
	return int(code), int(issue), C.GoString(path), int(reason)
}

func WritebackError() int { return int(C.od_get_writeback_error()) }

func SetDoorTimeLimit(limit, warning uint32) int {
	return int(C.odgo_boolean(C.int(C.od_set_door_time_limit(C.DWORD(limit), C.DWORD(warning)))))
}

const (
	TimeUnlimited = C.OD_TIME_UNLIMITED
	TimeBBS       = C.OD_TIME_BBS
	TimeStartup   = C.OD_TIME_STARTUP
	TimeHost      = C.OD_TIME_HOST
	TimeDoor      = C.OD_TIME_DOOR
)

func LaunchInfo() (int, bool, string, string, bool) {
	var local, keyed C.BOOL
	var id, number *C.char
	format := C.od_get_launch_info_ex(&local, &id, &number, &keyed)
	return int(format), local != 0, C.GoString(id), C.GoString(number), keyed != 0
}

func SampleTime() (int, uint32, uint32, uint16, int) {
	var seconds, at C.DWORD
	var ms C.WORD
	source := C.od_sample_time(&seconds, &at, &ms)
	return int(source), uint32(seconds), uint32(at), uint16(ms), int(C.odgo_boolean(C.int(flag(source != C.OD_TIME_ERROR))))
}

func EffectiveTime() (int, uint32, int) {
	var seconds C.DWORD
	source := C.od_effective_time(&seconds)
	return int(source), uint32(seconds), int(C.odgo_boolean(C.int(flag(source != C.OD_TIME_ERROR))))
}
func SetDoorDeadline(w Wait, warning uint32) int {
	return int(C.odgo_boolean(C.int(C.od_set_door_deadline(w.seconds, w.fraction, C.DWORD(warning)))))
}
func ClearDoorDeadline() int {
	return int(C.odgo_boolean(C.int(C.od_clear_door_deadline())))
}
func SetDoorMessages(warning, expiry *string) int {
	var w, e *C.char
	if warning != nil {
		w = C.CString(*warning)
		defer C.free(unsafe.Pointer(w))
	}
	if expiry != nil {
		e = C.CString(*expiry)
		defer C.free(unsafe.Pointer(e))
	}
	return int(C.odgo_boolean(C.int(C.od_set_door_messages(w, e))))
}

func SetSilent(silent bool) int {
	return int(C.odgo_boolean(C.int(C.od_set_silent(C.BOOL(flag(silent))))))
}

const (
	OverrideUsername   = C.OD_OVERRIDE_USERNAME
	OverrideLocation   = C.OD_OVERRIDE_LOCATION
	OverrideBbsname    = C.OD_OVERRIDE_BBSNAME
	OverrideColumns    = C.OD_OVERRIDE_COLUMNS
	OverrideRows       = C.OD_OVERRIDE_ROWS
	OverrideSecurity   = C.OD_OVERRIDE_SECURITY
	OverrideGraphics   = C.OD_OVERRIDE_GRAPHICS
	OverrideTimeleft   = C.OD_OVERRIDE_TIMELEFT
	OverrideNode       = C.OD_OVERRIDE_NODE
	OverrideTime       = C.OD_OVERRIDE_TIME
	OverrideSilent     = C.OD_OVERRIDE_SILENT
	OverrideEncoding   = C.OD_OVERRIDE_ENCODING
	OverrideConnection = C.OD_OVERRIDE_CONNECTION
	OverrideDrop       = C.OD_OVERRIDE_DROP
	OverrideLocal      = C.OD_OVERRIDE_LOCAL
)

func SetDropPath(path string) int {
	value := C.CString(path)
	defer C.free(unsafe.Pointer(value))
	return int(C.odgo_boolean(C.int(C.od_set_dropfile_path(value))))
}

func DropPath() (string, bool) {
	size := C.od_get_dropfile_path(nil, 0)
	if size == 0 {
		return "", false
	}
	value := make([]byte, size)
	if C.od_get_dropfile_path((*C.char)(unsafe.Pointer(&value[0])), size) != size {
		return "", false
	}
	return string(value[:size-1]), true
}

func SetOverrides(mask uint16) int {
	return int(C.odgo_boolean(C.int(C.od_set_overrides(C.WORD(mask)))))
}

func SetBinary(rx, tx bool) int {
	return int(C.odgo_boolean(C.int(C.od_set_telnet_binary_fallback(C.BOOL(flag(rx)), C.BOOL(flag(tx))))))
}

const Ended = C.OD_GO_ENDED
const Invalid = C.OD_GO_INVALID

func flag(value bool) C.int {
	if value {
		return 1
	}
	return 0
}

func CheckWildcat(record *Record, path string, explicit bool) (int, string, error) {
	var r *C.tODCaller
	if record != nil {
		r, path = record.ptr, record.Path
	}
	p := C.CString(path)
	defer C.free(unsafe.Pointer(p))
	var reason C.INT
	failed := make([]C.char, len(path)+16)
	code := C.od_check_wildcat(r, p, C.BOOL(flag(explicit)), &failed[0], C.size_t(len(failed)), &reason)
	runtime.KeepAlive(record)
	if failed[0] != 0 {
		path = C.GoString(&failed[0])
	}
	if reason != 0 {
		return int(code), path, syscall.Errno(reason)
	}
	return int(code), path, nil
}

func LocalStdioCompatible(path string, explicit bool) bool {
	p := C.CString(path)
	defer C.free(unsafe.Pointer(p))
	return C.od_local_stdio_compatible(p, C.BOOL(flag(explicit))) != 0
}

type Config struct {
	Notifications                                   bool
	Program, Version, DropFile, LogFile, Registry   string
	Local, Silent                                   bool
	Node, Minutes                                   uint16
	SetEncoding, UTF8, SetBinary, Receive, Transmit bool
}

func Prepare(cfg Config) int {
	c := C.odgo_config{
		notifications: flag(cfg.Notifications),
		program:       C.CString(cfg.Program), version: C.CString(cfg.Version),
		path: C.CString(cfg.DropFile), log_path: C.CString(cfg.LogFile),
		registry: C.CString(cfg.Registry), local: flag(cfg.Local), silent: flag(cfg.Silent),
		node: C.int(cfg.Node), minutes: C.int(cfg.Minutes), set_encoding: flag(cfg.SetEncoding),
		utf8: flag(cfg.UTF8), set_binary: flag(cfg.SetBinary), receive: flag(cfg.Receive),
		transmit: flag(cfg.Transmit),
	}
	// All five strings are copied into native storage before Prepare returns.
	defer C.free(unsafe.Pointer(c.program))
	defer C.free(unsafe.Pointer(c.version))
	defer C.free(unsafe.Pointer(c.path))
	defer C.free(unsafe.Pointer(c.log_path))
	defer C.free(unsafe.Pointer(c.registry))
	return int(C.odgo_start(&c))
}

func OpenLog() int { return int(C.odgo_log_open()) }

func Poll() int { return int(C.odgo_poll()) }

func Close(level int32, hangup bool) int { return int(C.odgo_close(C.int(level), flag(hangup))) }

func Start(record *Record) int {
	var p *C.tODCaller
	if record != nil {
		p = record.ptr
	}
	status := int(C.odgo_initialize(unsafe.Pointer(p)))
	runtime.KeepAlive(record)
	return status
}

type Record struct {
	ptr                                                       *C.tODCaller
	Format                                                    byte
	UTF8                                                      bool
	Path, Name, Alias, ID, Number, Node, Connection, Endpoint string
}

const (
	DropAllowBlankAccount = C.OD_DROP_ALLOW_BLANK_ACCOUNT
	DropDetect            = C.OD_DROP_DETECT
	DropRead              = C.OD_DROP_READ
	DropSearch            = C.OD_DROP_SEARCH
	DropMissing           = C.OD_DROP_MISSING
	DropAmbiguous         = C.OD_DROP_AMBIGUOUS
	DropMismatch          = C.OD_DROP_MISMATCH
	DropInvalid           = C.OD_DROP_INVALID
	DropIO                = C.OD_DROP_IO
)

func Inspect(path string, mode int, formats []byte) (*Record, int, string, string, error) {
	if len(formats) == 0 || len(formats) > 65535 {
		return nil, DropInvalid, "format count", path, nil
	}
	list := make([]C.INT, len(formats))
	for i, format := range formats {
		list[i] = C.INT(format)
	}
	s := C.CString(path)
	defer C.free(unsafe.Pointer(s))
	var r *C.tODCaller
	var code C.INT
	var reason C.INT
	failed := make([]C.char, len(path)+16)
	if why := C.od_inspect_dropfile_detailed(s, C.INT(mode), &list[0], C.WORD(len(list)), &r, &code, &failed[0], C.size_t(len(failed)), &reason); why != nil {
		var cause error
		if reason != 0 {
			cause = syscall.Errno(reason)
		}
		if failed[0] != 0 {
			path = C.GoString(&failed[0])
		}
		return nil, int(code), C.GoString(why), path, cause
	}
	result := &Record{r, byte(r.format), r.utf8 != 0, C.GoString(r.path), C.GoString(r.name), C.GoString(r.alias), C.GoString(r.id),
		C.GoString(r.number), C.GoString(r.node), C.GoString(r.connection), C.GoString(r.endpoint)}
	runtime.AddCleanup(result, func(p *C.tODCaller) { C.od_free_dropfile(p) }, r)
	return result, 0, "", "", nil
}

type Transport struct {
	Method             string
	Handle             uintptr
	Baud               uint32
	HasHandle, HasBaud bool
}

func (r *Record) Transport() Transport {
	defer runtime.KeepAlive(r)
	var t C.tODTransport
	if C.od_get_dropfile_transport(r.ptr, &t) == 0 || t.method == C.OD_TRANSPORT_UNKNOWN {
		return Transport{}
	}
	return Transport{C.GoString(r.ptr.connection), uintptr(t.handle), uint32(t.baud), t.has_handle != 0, t.has_baud != 0}
}

type Source struct {
	Minutes, Seconds, Deadline, Baud, LockedBaud, Port, Security, Columns, Rows, BBSName, Location *string
	ANSI, Avatar, RIP, LocalDisplay                                                                *bool
}

func (r *Record) Source() (Source, bool) {
	defer runtime.KeepAlive(r)
	var s C.tODDropSource
	if C.od_get_dropfile_source(r.ptr, &s) == 0 {
		return Source{}, false
	}
	text := func(p *C.char) *string {
		if p == nil {
			return nil
		}
		out := C.GoString(p)
		return &out
	}
	flag := func(n C.INT) *bool {
		if n < 0 {
			return nil
		}
		out := n != 0
		return &out
	}
	return Source{
		Minutes:      text(s.minutes),
		Seconds:      text(s.seconds),
		Deadline:     text(s.deadline),
		Baud:         text(s.baud),
		LockedBaud:   text(s.locked_baud),
		Port:         text(s.port),
		Security:     text(s.security),
		Columns:      text(s.columns),
		Rows:         text(s.rows),
		BBSName:      text(s.bbs_name),
		Location:     text(s.location),
		ANSI:         flag(s.ansi),
		Avatar:       flag(s.avatar),
		RIP:          flag(s.rip),
		LocalDisplay: flag(s.local_display),
	}, true
}
