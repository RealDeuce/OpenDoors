//go:build unix

package opendoors

import (
	"os"
	"os/signal"
	"syscall"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// Keep signal masks out of the migrating application goroutine. A caller
// that selected DisableSIGHUP in BeforeInit owns delivery instead.
func watchHangup() func() {
	f, _ := native.Lookup("od_disable")
	flags := DisableFlags(f.Number())
	if flags&DisableSIGHUP != 0 {
		return func() {}
	}
	f.SetNumber(uint64(flags | DisableSIGHUP))
	hup := make(chan os.Signal, 1)
	signal.Notify(hup, syscall.SIGHUP)
	done := make(chan struct{})
	go func() {
		defer close(done)
		for range hup {
			NotifyHangup()
		}
	}()
	return func() {
		signal.Stop(hup)
		close(hup)
		<-done
	}
}

// NotifyHangup reports carrier loss for a Unix stdio session. It can run
// from any goroutine, including one receiving SIGHUP via os/signal.Notify.
// Set DisableSIGHUP in Setup.BeforeInit when handling the signal yourself.
// The next carrier check observes the loss. This call does not wake a wait.
func NotifyHangup() { native.NotifyHangup() }
