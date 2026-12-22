//go:build unix

package native

// #include <OpenDoor.h>
import "C"

func NotifyHangup() { C.od_notify_hangup() }
