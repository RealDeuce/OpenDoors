package opendoors_test

import (
	"errors"
	"slices"
	"testing"
	"time"

	od "github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

func TestGoroutines(t *testing.T) {
	t.Run("read", func(t *testing.T) {
		isolated(t, "TestGoroutines", "read", true, func(t *testing.T) {
			cfg, peer := remote(t, false, "IBM437", true)
			var door *od.Door
			entered, resume := make(chan error, 1), make(chan struct{})
			setup := od.Setup{Hooks: od.Hooks{Kernel: func(*od.HookContext) {
				if door == nil {
					return
				}
				d := door
				door = nil
				entered <- d.Poll()
				<-resume
			}}}
			must(t, cfg.RunWith(setup, func(d *od.Door) error {
				door = d
				read := make(chan error, 1)
				go func() {
					_, err := d.ReadKey()
					read <- err
				}()
				err := <-entered
				if !errors.Is(err, od.ErrBusy) {
					close(resume)
					send(t, peer, "k")
					t.Fatalf("hook reentry: %v", err)
				}
				stream := d.RawStream()
				must(t, stream.SetWriteDeadline(time.Now().Add(15*time.Millisecond)))
				written := make(chan error, 1)
				go func() { _, err := stream.Write([]byte("late")); written <- err }()
				result := make(chan error, 3)
				other := *d
				go func() { result <- other.Poll() }()
				go func() { _, err := d.DrainNotifications(); result <- err }()
				go func() { _, err := od.SplitCommandLine("a b"); result <- err }()
				select {
				case err := <-result:
					t.Errorf("call escaped active read: %v", err)
				case <-time.After(30 * time.Millisecond):
				}
				close(resume)
				send(t, peer, "k")
				must(t, <-read)
				if err := <-written; !errors.Is(err, od.ErrTimeout) {
					t.Errorf("queued write: %v", err)
				}
				if t.Failed() {
					return nil
				}
				for range 3 {
					must(t, <-result)
				}
				return d.UpdateSettings(func(*od.Settings) error {
					if !errors.Is(d.Poll(), od.ErrBusy) {
						t.Error("settings reentry")
					}
					return nil
				})
			}))
		})
	})
	t.Run("shutdown", func(t *testing.T) {
		isolated(t, "TestGoroutines", "shutdown", false, func(t *testing.T) {
			cfg := od.Config{Local: true, Silent: true}
			active, resume := make(chan struct{}), make(chan struct{})
			worker, queued, run := make(chan error, 1), make(chan error, 1), make(chan error, 1)
			var armed bool
			setup := od.Setup{Hooks: od.Hooks{Kernel: func(*od.HookContext) {
				if armed {
					armed = false
					close(active)
					<-resume
				}
			}}}
			leaving := make(chan struct{})
			go func() {
				run <- cfg.RunWith(setup, func(d *od.Door) error {
					armed = true
					go func() { worker <- d.Poll() }()
					<-active
					go func() { queued <- d.Poll() }()
					close(leaving)
					return nil
				})
			}()
			<-leaving
			select {
			case err := <-run:
				close(resume)
				t.Fatalf("cleanup bypassed active call: %v", err)
			case <-time.After(30 * time.Millisecond):
			}
			close(resume)
			must(t, <-worker)
			must(t, <-run)
			if err := <-queued; !errors.Is(err, od.ErrSessionEnded) {
				t.Fatalf("queued after callback: %v", err)
			}
		})
	})
	t.Run("windows", func(t *testing.T) {
		isolated(t, "TestGoroutines", "windows", false, func(t *testing.T) {
			cfg := od.Config{Local: true, Silent: true}
			must(t, cfg.Run(func(d *od.Door) error {
				box := od.Rect{Right: 16, Bottom: 5}
				before, err := d.ReadCells(box)
				must(t, err)
				ready, release, done := make(chan struct{}), make(chan struct{}), make(chan error, 1)
				must(t, d.WithWindow(box, od.WindowStyle{Title: "first", Border: 13}, func() error {
					go func() {
						done <- d.WithWindow(box, od.WindowStyle{Title: "second", Border: 7}, func() error {
							close(ready)
							<-release
							return nil
						})
					}()
					select {
					case <-ready:
					case err := <-done:
						t.Fatalf("second window: %v", err)
					}
					return nil
				}))
				close(release)
				must(t, <-done)
				after, err := d.ReadCells(box)
				must(t, err)
				if !slices.Equal(before, after) {
					t.Fatal("windows restored out of order")
				}
				return nil
			}))
		})
	})
	t.Run("scopes", func(t *testing.T) {
		isolated(t, "TestGoroutines", "scopes", false, func(t *testing.T) {
			cfg := od.Config{Local: true, Silent: true}
			must(t, cfg.Run(func(d *od.Door) error {
				// Start A, start B, finish A, finish B.
				first, last, done := make(chan struct{}), make(chan struct{}), make(chan error, 1)
				must(t, d.WithUnsolicitedOutputDisabled(func() error {
					go func() {
						done <- d.WithUnsolicitedOutputDisabled(func() error {
							close(first)
							<-last
							return nil
						})
					}()
					<-first
					return nil
				}))
				previous, err := d.SetUnsolicitedOutput(false)
				close(last)
				must(t, err)
				must(t, <-done)
				restored, err := d.SetUnsolicitedOutput(true)
				must(t, err)
				if previous || !restored {
					t.Fatalf("overlapping scopes: during=%v after=%v", previous, restored)
				}
				return nil
			}))
		})
	})
}
