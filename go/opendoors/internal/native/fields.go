package native

/*
#include <OpenDoor.h>
extern tODControl *odgo_control(void);
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

// Compute offsets using the target header. memcpy also handles unaligned
// pointer slots in the packed Windows control block.
typedef struct {
    const char *name;
    size_t offset, width;
    int indirect;
} odgo_field;
#define FIELD(n) {#n, offsetof(tODControl, n), sizeof(((tODControl *)0)->n), 0},
#define STRING_FIELD(n) {#n, offsetof(tODControl, n), sizeof(((tODControl *)0)->n), 1},
static const odgo_field fields[] = {
#include "fields.h"
};
static const odgo_field *field_at(int i) {
    return i < sizeof(fields)/sizeof(*fields) ? &fields[i] : NULL;
}
static char *get_string(size_t offset) {
    char *p;
    memcpy(&p, (char *)odgo_control()+offset, sizeof(p));
    return p;
}
static void put_string(size_t offset, char *p) {
    memcpy((char *)odgo_control()+offset, &p, sizeof(p));
}
*/
import "C"

import (
	"encoding/binary"
	"unsafe"
)

// Field identifies a control member, never a Go mirror of the C layout.
type Field struct {
	Offset, Width int
	Indirect      bool
}

var fields = func() map[string]Field {
	out := map[string]Field{}
	for i := 0; ; i++ {
		f := C.field_at(C.int(i))
		if f == nil {
			return out
		}
		out[C.GoString(f.name)] = Field{int(f.offset), int(f.width), f.indirect != 0}
	}
}()

func Lookup(name string) (Field, bool) {
	f, ok := fields[name]
	return f, ok
}

func (f Field) Element(i, n int) Field {
	f.Width /= n
	f.Offset += i * f.Width
	return f
}

func (f Field) bytes() []byte {
	return unsafe.Slice((*byte)(unsafe.Add(unsafe.Pointer(C.odgo_control()), f.Offset)), f.Width)
}

func (f Field) Number() uint64 {
	b := f.bytes()
	switch len(b) {
	case 1:
		return uint64(b[0])
	case 2:
		return uint64(binary.NativeEndian.Uint16(b))
	case 4:
		return uint64(binary.NativeEndian.Uint32(b))
	case 8:
		return binary.NativeEndian.Uint64(b)
	}
	panic("invalid control field width")
}

func (f Field) SetNumber(n uint64) {
	b := f.bytes()
	switch len(b) {
	case 1:
		b[0] = byte(n)
	case 2:
		binary.NativeEndian.PutUint16(b, uint16(n))
	case 4:
		binary.NativeEndian.PutUint32(b, uint32(n))
	case 8:
		binary.NativeEndian.PutUint64(b, n)
	default:
		panic("invalid control field width")
	}
}

func (f Field) Text() string {
	if f.Indirect {
		return C.GoString(C.get_string(C.size_t(f.Offset)))
	}
	b := f.bytes()
	for i, c := range b {
		if c == 0 {
			return string(b[:i])
		}
	}
	return string(b)
}

// Only free strings allocated here. OpenDoors owns its original defaults.
var retained = make(map[int]*C.char)

func (f Field) SetText(s string) {
	if !f.Indirect {
		b := f.bytes()
		clear(b)
		copy(b, s)
		return
	}
	p := C.CString(s)
	C.put_string(C.size_t(f.Offset), p)
	C.free(unsafe.Pointer(retained[f.Offset]))
	retained[f.Offset] = p
}

func ReleaseSettings() {
	for off, p := range retained {
		if C.get_string(C.size_t(off)) == p {
			C.put_string(C.size_t(off), nil)
		}
		C.free(unsafe.Pointer(p))
	}
	clear(retained)
}
