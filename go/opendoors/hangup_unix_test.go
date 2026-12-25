//go:build unix

package opendoors_test

import (
	"errors"
	"os"
	"syscall"
	"testing"
	"time"

	od "github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

func TestNotifyHangup(t *testing.T) {
	for _, mode := range []string{"stdio", "automatic", "kernel"} {
		t.Run(mode, func(t *testing.T) {
			isolated(t, "TestNotifyHangup", mode, true, func(t *testing.T) {
				drop := "1.0\nstdio\n\nCaller\nkey\n80\n25\nY\nN\n1.332\n\nIBM437\nen-US\nFixture BBS\nTest Board\nTest Sysop\n90\n1\nN\n"
				must(t, os.WriteFile(os.Getenv("BBSDEV_DRP"), []byte(drop), 0600))
				setup := od.Setup{BeforeInit: func(s *od.Settings) error {
					if mode != "kernel" {
						s.Options.Disabled |= od.DisableCarrierDetection
					}
					if mode == "stdio" {
						s.Options.Disabled |= od.DisableSIGHUP
					}
					return nil
				}}
				cfg := od.Config{Silent: true}
				must(t, cfg.RunWith(setup, func(d *od.Door) error {
					if c, err := d.Connection(); err != nil || c != od.Connected {
						t.Fatal(c, err)
					}
					if mode == "automatic" {
						settings, err := d.Settings()
						must(t, err)
						if settings.Options.Disabled&od.DisableSIGHUP == 0 {
							t.Fatal("Go left SIGHUP masking to C")
						}
						must(t, syscall.Kill(os.Getpid(), syscall.SIGHUP))
						until := time.Now().Add(2 * time.Second)
						for {
							c, err := d.Connection()
							must(t, err)
							if c == od.Disconnected {
								return nil
							}
							if time.Now().After(until) {
								t.Fatal("hangup was not forwarded")
							}
							time.Sleep(time.Millisecond)
						}
					}
					done := make(chan struct{})
					go func() {
						od.NotifyHangup()
						close(done)
					}()
					<-done
					if mode == "kernel" {
						if err := d.Poll(); !errors.Is(err, od.ErrSessionEnded) {
							t.Fatal(err)
						}
						if info, ok := d.ExitInfo(); !ok || info.Reason != od.ReasonCarrierLost || info.Hangup {
							t.Fatal(info, ok)
						}
						return nil
					}
					if c, err := d.Connection(); err != nil || c != od.Disconnected {
						t.Fatal(c, err)
					}
					return nil
				}))
			})
		})
	}
}
