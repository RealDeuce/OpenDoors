package native

/*
#include <stdlib.h>
#include <OpenDoor.h>
#include "bridge.h"
static int parse_gui(char *line) {
#ifdef ODPLAT_WIN32
    od_parse_cmd_line(line);
    return odgo_result();
#else
    return ERR_UNSUPPORTED;
#endif
}
static int run_program(int wait, char *path, char **args, char **env) {
    return od_spawnvpe(wait ? P_WAIT : P_NOWAIT, path,
        (const char *const *)args, (const char *const *)env);
}
static void parse_args(int count, char **args) {
#ifdef ODPLAT_WIN32
    od_parse_cmd_line_cons(count, args);
#else
    od_parse_cmd_line(count, args);
#endif
}
*/
import "C"
import "unsafe"

func Elapsed() (uint64, int) {
	var seconds C.DWORD
	var ms C.WORD
	C.odgo_begin()
	C.od_get_time(&seconds, &ms)
	return uint64(seconds)*1000 + uint64(ms), int(C.odgo_result())
}

func Until(ms uint64) Wait {
	return Wait{seconds: C.DWORD(ms / 1000), fraction: C.WORD(ms % 1000), timed: true}
}

func EightBit() (bool, int) {
	C.odgo_begin()
	b := C.od_get_user_8bit()
	return b != 0, int(C.odgo_result())
}

func SetEightBit(enabled bool) int {
	C.odgo_begin()
	return int(C.odgo_boolean(C.int(C.od_set_user_8bit(C.BOOL(flag(enabled))))))
}

func TTY() (bool, int) {
	C.odgo_begin()
	b := C.od_local_display_is_tty()
	return b != 0, int(C.odgo_result())
}

func DTR(high bool) int {
	C.odgo_begin()
	C.od_set_dtr(C.BOOL(flag(high)))
	return int(C.odgo_result())
}

func Detect() int {
	C.odgo_begin()
	C.od_autodetect(C.DETECT_NORMAL)
	return int(C.odgo_result())
}

func Chat() int {
	C.odgo_begin()
	C.od_chat()
	return int(C.odgo_boolean(1))
}

func Personality(name string) int {
	p := C.CString(name)
	defer C.free(unsafe.Pointer(p))
	C.odgo_begin()
	return int(C.odgo_boolean(C.int(C.od_set_personality(p))))
}

func StatusLine(index int) int {
	C.odgo_begin()
	C.od_set_statusline(C.INT(index))
	return int(C.odgo_result())
}

func Split(text string) ([]string, bool) {
	p := C.CString(text)
	defer C.free(unsafe.Pointer(p))
	var n C.INT
	v := C.od_split_cmd_line(p, &n)
	if v == nil {
		return nil, false
	}
	defer C.od_free_split_cmd_line(v)
	args := make([]string, 0, n)
	for i, item := range unsafe.Slice(v, n) {
		if i > 0 {
			args = append(args, C.GoString(item))
		}
	}
	return args, true
}

// Keep original allocations separate from the mutable argv passed to C.
func vector(args []string) (**C.char, func()) {
	if args == nil {
		return nil, func() {}
	}
	mem := C.calloc(C.size_t(len(args)+1), C.size_t(unsafe.Sizeof(uintptr(0))))
	data := unsafe.Slice((**C.char)(mem), len(args))
	saved := make([]*C.char, len(args))
	for i, s := range args {
		saved[i] = C.CString(s)
		data[i] = saved[i]
	}
	return (**C.char)(mem), func() {
		for _, s := range saved {
			C.free(unsafe.Pointer(s))
		}
		C.free(mem)
	}
}

func Program(path string, args, env []string, wait bool) (int, int) {
	p := C.CString(path)
	defer C.free(unsafe.Pointer(p))
	argv, freeArgs := vector(args)
	defer freeArgs()
	envp, freeEnv := vector(env)
	defer freeEnv()
	C.odgo_begin()
	status := C.run_program(flag(wait), p, argv, envp)
	return int(status), int(C.odgo_boolean(flag(status != -1)))
}

func Command(line string) int {
	p := C.CString(line)
	defer C.free(unsafe.Pointer(p))
	C.odgo_begin()
	return int(C.odgo_boolean(C.int(C.od_spawn(p))))
}

func SetLogPath(path string) {
	p := C.CString(path)
	defer C.free(unsafe.Pointer(p))
	C.odgo_log_path(p)
}

func ParseArgs(args []string) int {
	argv, release := vector(args)
	defer release()
	C.odgo_begin()
	C.parse_args(C.int(len(args)), argv)
	return int(C.odgo_result())
}

func ParseGUI(line string) int {
	p := C.CString(line)
	defer C.free(unsafe.Pointer(p))
	C.odgo_begin()
	return int(C.parse_gui(p))
}
