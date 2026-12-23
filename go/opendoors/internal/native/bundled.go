//go:build !opendoors_system

package native

/*
#cgo CFLAGS: -I${SRCDIR}/../../../../include -I${SRCDIR}/../../../../src -DHAS_INTTYPES_H -DOPENDOORS_HAVE_VSNPRINTF=1
#cgo darwin CFLAGS: -D__unix__
#cgo windows CFLAGS: -DOD_WIN32_STATIC
#cgo windows LDFLAGS: -lws2_32 -luser32 -lgdi32 -ladvapi32 -lshell32 -luuid -lcomctl32
*/
import "C"

import _ "github.com/RealDeuce/OpenDoors/v6" // Track C sources and headers outside this directory.
