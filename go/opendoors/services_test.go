package opendoors_test

import (
	"errors"
	"net"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"testing"
	"time"

	od "github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

func TestServices(t *testing.T) {
	for _, scenario := range []string{"default", "menu", "warning", "disconnected", "setup"} {
		t.Run(scenario, func(t *testing.T) {
			bbsdev := scenario == "menu" || scenario == "disconnected"
			isolated(t, "TestServices", scenario, bbsdev, func(t *testing.T) {
				cfg := od.Config{Local: true, Silent: true}
				var peer net.Conn
				if bbsdev {
					cfg, peer = remote(t, false, "UTF-8", true)
				}
				cfg.Notifications = scenario != "default"
				switch scenario {
				case "warning":
					cfg.Inactivity = &od.Inactivity{Warning: 5 * time.Second, Timeout: 5 * time.Second}
				case "menu":
					cfg.LogFile = "session.log"
				case "setup":
					cfg.LogFile = "missing/session.log"
					noCall := func(*od.Door) error { t.Fatal("entered failed session"); return nil }
					err := cfg.Run(noCall)
					var op *od.OpError
					if !errors.Is(err, od.ErrInitialization) || !errors.Is(err, od.ErrNative) ||
						!errors.As(err, &op) || op.Op != "open log" || op.NativeCode == 0 {
						t.Fatalf("missing initialization or log diagnostic: %v", err)
					}
					if err := cfg.Run(noCall); !errors.Is(err, od.ErrAlreadyInitialized) {
						t.Fatal(err)
					}
					return
				}
				var expired *od.Door
				must(t, cfg.Run(func(d *od.Door) error {
					expired = d
					drain := func() []od.Notification {
						events, err := d.DrainNotifications()
						must(t, err)
						return events
					}
					switch scenario {
					case "default":
						if !errors.Is(d.Log("ignored"), od.ErrUnsupported) {
							t.Fatal("unconfigured log")
						}
						if d.WithReservation("Vote", time.Second, func() error { return nil }) == nil {
							t.Fatal("unconfigured registry")
						}
					case "menu":
						if !errors.Is(d.Log("bad\nmessage"), od.ErrInvalidParameter) {
							t.Fatal("accepted linebreak")
						}
						must(t, d.Log("Vote recorded 100%"))
						if _, _, err := d.Menu("menu", ""); !errors.Is(err, od.ErrInvalidParameter) {
							t.Fatal(err)
						}
						if _, ok, err := d.Menu("menu", "AB"); ok || err != nil {
							t.Fatal(ok, err)
						}
						must(t, os.WriteFile("menu.ans", []byte("choice"), 0600))
						// Native prompts consume input outside the Go decoder.
						// A later LF belongs to the next prompt even after a CR.
						beforePrompt := func(keys string) {
							t.Helper()
							send(t, peer, "line\r"+keys)
							if line, err := d.ReadLine(4); line != "line" || err != nil {
								t.Fatal(line, err)
							}
						}
						afterPrompt := func() {
							t.Helper()
							send(t, peer, "\n")
							ev, ok, err := d.ReadEventTimeout(time.Second)
							if err != nil || !ok || ev.Key.Rune != '\n' {
								t.Errorf("lost LF after native prompt: %v %v %v", ev, ok, err)
							}
						}
						beforePrompt("b")
						if r, ok, err := d.Menu("menu", "AB"); !ok || r != 'B' || err != nil {
							t.Fatal(r, ok, err)
						}
						afterPrompt()
						beforePrompt("\r")
						_, pageErr := d.CanPage()
						must(t, pageErr)
						must(t, d.PageSysop())
						afterPrompt()
						send(t, peer, "\xc3")
						if _, ok, err := d.ReadEventTimeout(25 * time.Millisecond); ok || err != nil {
							t.Fatal(ok, err)
						}
						if _, _, err := d.Menu("menu", "AB"); !errors.Is(err, od.ErrUnsupported) {
							t.Fatal(err)
						}
						if !errors.Is(d.PageSysop(), od.ErrUnsupported) {
							t.Fatal("pending input discarded")
						}
						send(t, peer, "\xa9")
						if k, err := d.ReadKey(); k.Rune != 'é' || err != nil {
							t.Fatal(k, err)
						}
					case "warning":
						must(t, d.WithUnsolicitedOutputDisabled(func() error {
							must(t, d.ResetInactivity())
							must(t, d.Sleep(1200*time.Millisecond))
							if len(drain()) != 0 {
								t.Fatal("early warning")
							}
							return nil
						}))
						if ev := drain(); len(ev) != 1 || ev[0].Kind != od.TimeMessage || !strings.Contains(ev[0].Message, "Inactivity") {
							t.Fatal(ev)
						}
					case "disconnected":
						must(t, peer.Close())
						for i := 0; i < 100; i++ {
							conn, err := d.Connection()
							must(t, err)
							if conn == od.Disconnected {
								break
							}
							time.Sleep(5 * time.Millisecond)
						}
						if c, err := d.Connection(); err != nil || c != od.Disconnected {
							t.Fatal(c, err)
						}
						if ev := drain(); len(ev) != 1 || ev[0].Kind != od.CarrierLost {
							t.Fatal(ev)
						}
					}
					if ev := drain(); len(ev) != 0 {
						t.Fatal(ev)
					}
					return nil
				}))
				if _, err := expired.DrainNotifications(); !errors.Is(err, od.ErrSessionEnded) {
					t.Fatal(err)
				}
				if scenario == "menu" {
					data, err := os.ReadFile("session.log")
					must(t, err)
					if strings.Contains(string(data), "bad") || strings.Count(string(data), "Vote recorded 100%") != 1 {
						t.Fatal(string(data))
					}
				}
			})
		})
	}
}

func TestReservation(t *testing.T) {
	// A local session has one shared identity. Use two independent remote nodes.
	if os.Getenv("OD_GO_REGISTRY") == "" {
		root := t.TempDir()
		exe, err := os.Executable()
		must(t, err)
		start := func(role string) *exec.Cmd {
			cmd := exec.Command(exe, "-test.run=^TestReservation$/^"+role+"$", "-test.timeout=15s")
			cmd.Env = append(os.Environ(), "OD_GO_REGISTRY="+root)
			cmd.Stdout = os.Stdout
			cmd.Stderr = os.Stderr
			must(t, cmd.Start())
			t.Cleanup(func() {
				if cmd.ProcessState == nil {
					cmd.Process.Kill()
					cmd.Wait()
				}
			})
			return cmd
		}
		holder := start("holder")
		waitFile(t, filepath.Join(root, "ready"))
		contender := start("contender")
		must(t, contender.Wait())
		must(t, holder.Wait())
		return
	}
	for _, scenario := range []string{"holder", "contender"} {
		t.Run(scenario, func(t *testing.T) {
			isolated(t, "TestReservation", scenario, false, func(t *testing.T) {
				cfg, _ := remote(t, true, "IBM437", true)
				data, err := os.ReadFile(cfg.DropFile)
				must(t, err)
				node := "1"
				if scenario == "contender" {
					node = "2"
				}
				must(t, os.WriteFile(cfg.DropFile, []byte(strings.TrimSuffix(string(data), "3\n")+node+"\n"), 0600))
				shared := os.Getenv("OD_GO_REGISTRY")
				cfg.Registry = filepath.Join(shared, "VOTE.SYN")
				must(t, cfg.Run(func(d *od.Door) error {
					if scenario == "holder" {
						return d.WithReservation("VoteUsers", time.Second, func() error {
							must(t, os.WriteFile(filepath.Join(shared, "ready"), nil, 0600))
							waitFile(t, filepath.Join(shared, "release"))
							return nil
						})
					}
					noop := func() error { return nil }
					for _, name := range []string{"", "x\n", "é", strings.Repeat("X", 32)} {
						if err := d.WithReservation(name, 0, noop); !errors.Is(err, od.ErrInvalidParameter) {
							t.Fatal(name, err)
						}
					}
					for _, delay := range []time.Duration{0, 35 * time.Millisecond} {
						if err := d.WithReservation("VoteUsers", delay, noop); !errors.Is(err, od.ErrTimeout) {
							t.Fatal(delay, err)
						}
					}
					must(t, d.WithReservation("VoteQuestions", 0, func() error {
						must(t, d.Poll())
						if _, err := d.RequestReservation("Other"); !errors.Is(err, od.ErrBusy) {
							t.Fatalf("second ticket during work: %v", err)
						}
						done := make(chan error, 1)
						go func() { done <- d.Poll() }()
						return <-done
					}))
					must(t, os.WriteFile(filepath.Join(shared, "release"), nil, 0600))
					marker := errors.New("write failed")
					if err := d.WithReservation("VoteUsers", 2*time.Second, func() error { return marker }); !errors.Is(err, marker) {
						t.Fatal(err)
					}
					func() {
						defer func() {
							if recover() != marker {
								t.Fatal("lost panic")
							}
						}()
						d.WithReservation("VoteUsers", time.Second, func() error { panic(marker) })
					}()
					return d.WithReservation("VoteUsers", time.Second, noop)
				}))
			})
		})
	}
}

func waitFile(t *testing.T, path string) {
	t.Helper()
	for range 500 {
		if _, err := os.Stat(path); err == nil {
			return
		}
		time.Sleep(10 * time.Millisecond)
	}
	t.Fatal("timed out", path)
}

func TestFileLock(t *testing.T) {
	missing := filepath.Join(t.TempDir(), "absent", "Ω.lock")
	_, err := od.LockFile(missing, od.SharedLock, 0, od.PortableLock)
	var problem *os.PathError
	if !errors.As(err, &problem) || problem.Op != "open" || problem.Path != missing || !errors.Is(err, os.ErrNotExist) || !errors.Is(err, od.ErrNative) {
		t.Fatalf("missing lock: %v", err)
	}
	name := filepath.Join(t.TempDir(), "Ω.lock")
	if ticket, ok, err := od.TryLockFile(missing, od.SharedLock, od.PortableLock); ticket != nil || ok || !errors.As(err, &problem) || !errors.Is(err, os.ErrNotExist) {
		t.Fatalf("missing: %v", err)
	}
	writer, ok, err := od.TryLockFile(name, od.ExclusiveLock, od.NativeLock)
	if err != nil || writer == nil || !ok {
		t.Fatal(err)
	}
	if ticket, ok, err := od.TryLockFile(name, od.SharedLock, od.NativeLock); ticket != nil || ok || err != nil {
		t.Fatalf("busy: %v", err)
	}
	if err = writer.Close(); err != nil {
		t.Fatal(err)
	}
	reader, err := od.LockFile(name, od.SharedLock, 0, od.NativeLock)
	if err != nil {
		t.Fatal(err)
	}
	defer reader.Close()
	if _, err := od.LockFile(name, od.ExclusiveLock, 0, od.NativeLock); !errors.Is(err, od.ErrTimeout) {
		t.Fatal(err)
	}

	path := filepath.Join(t.TempDir(), "game.lock")
	first, err := od.LockFile(path, od.SharedLock, 0, od.PortableLock)
	if err != nil {
		t.Fatal(err)
	}
	defer first.Close()
	second, err := od.LockFile(path, od.SharedLock, 0, od.PortableLock)
	if err != nil {
		t.Fatal(err)
	}
	defer second.Close()
	alias := *first
	if err := alias.Close(); err != nil {
		t.Fatal(err)
	}
	if err := first.Close(); err != nil {
		t.Fatal(err)
	}
	if _, err := od.LockFile(path, od.ExclusiveLock, 0, od.PortableLock); !errors.Is(err, od.ErrTimeout) {
		t.Fatal(err)
	}
	result := make(chan error, 1)
	go func() {
		writer, err := od.LockFile(path, od.ExclusiveLock, 2*time.Second, od.PortableLock)
		if err == nil {
			err = writer.Close()
		}
		result <- err
	}()
	if err := second.Close(); err != nil {
		t.Fatal(err)
	}
	if err := <-result; err != nil {
		t.Fatal(err)
	}
}

func TestCanvas(t *testing.T) {
	c, err := od.NewCanvas(2, 1)
	if err != nil {
		t.Fatal(err)
	}
	defer c.Close()
	var d od.Door
	if err = d.Present(c, od.OutputRemote, od.CanvasMode{}, -1, 0); !errors.Is(err, od.ErrInvalidParameter) {
		t.Fatal(err)
	}
	g := od.Glyph{Character: '丁', Width: 2}
	if err = c.Put(0, 0, g); err != nil {
		t.Fatal(err)
	}
	if err = c.Put(1, 0, g); !errors.Is(err, od.ErrInvalidParameter) {
		t.Fatal(err)
	}
	if err = c.Invalidate(od.OutputRemote); err != nil {
		t.Fatal(err)
	}
	alias := *c
	alias.Close()
	if err = c.Put(0, 0, g); err == nil {
		t.Fatal("used closed frame")
	}
}
