package native

// #include "bridge.h"
import "C"

type User struct {
	Name, Alias, Location, ID string
	Security                  uint16
	UTF8                      bool
}

func GetUser() (User, int) {
	var u C.odgo_user
	if code := C.odgo_get_user(&u); code != 0 {
		return User{}, int(code)
	}
	// Copy the transient ID before another session operation can invalidate it.
	return User{ID: C.GoString(u.id), Name: C.GoString(&u.name[0]), Alias: C.GoString(&u.alias[0]),
		Location: C.GoString(&u.location[0]), Security: uint16(u.security), UTF8: u.utf8 != 0}, 0
}

func System() (name, sysop string, node uint16, utf8 bool) {
	var s C.odgo_system
	C.odgo_get_system(&s)
	return C.GoString(&s.name[0]), C.GoString(&s.sysop[0]), uint16(s.node), s.utf8 != 0
}

func Terminal() (columns, rows int, ansi bool, rip int, utf8 bool) {
	var t C.odgo_terminal
	C.odgo_get_terminal(&t)
	return int(t.columns), int(t.rows), t.ansi != 0, int(t.rip), t.utf8 != 0
}

func Connection() (local, carrier bool, code int) {
	var l, c C.int
	rc := C.odgo_connection(&l, &c)
	return l != 0, c != 0, int(rc)
}

func Inactivity() (warning, timeout int) {
	var w, t C.int
	C.odgo_get_inactivity(&w, &t)
	return int(w), int(t)
}

func SetInactivity(warning, timeout int) { C.odgo_set_inactivity(C.int(warning), C.int(timeout)) }
func Minutes() int                       { return int(C.odgo_minutes()) }
func SetMinutes(n int) int               { return int(C.odgo_set_minutes(C.int(n))) }
