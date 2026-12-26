package opendoors_test

import (
	"bytes"
	"errors"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"testing"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

func TestLifecycle(t *testing.T) {
	for _, scenario := range []string{"legacy-file", "legacy-missing", "return", "panic", "hangup", "scope", "flush", "error", "race", "fatal"} {
		t.Run(scenario, func(t *testing.T) {
			if scenario == "flush" && runtime.GOOS == "windows" {
				t.Skip("POSIX stdio transport")
			}
			if os.Getenv("OD_GO_CASE") == scenario {
				lifecycle(t, scenario)
				return
			}
			exe, err := os.Executable()
			if err != nil {
				t.Fatal(err)
			}
			cmd := exec.Command(exe, "-test.run=^TestLifecycle$/^"+scenario+"$", "-test.timeout=10s")
			cmd.Dir = t.TempDir()
			cmd.Env = append(os.Environ(), "OD_GO_CASE="+scenario, "BBSDEV_DRP="+filepath.Join(cmd.Dir, "absent.drp"))
			cmd.Env = append(cmd.Env, "OPENDOORS_LOCAL_DISPLAY=off")
			if scenario == "flush" {
				cmd.Env = append(cmd.Env, "LC_ALL=C.UTF-8")
			}
			if scenario == "fatal" {
				cmd.Env = append(cmd.Env, "BBSDEV_DRP=invalid-relative-path")
			}
			out, err := cmd.CombinedOutput()
			if scenario == "fatal" {
				if cmd.ProcessState.ExitCode() != 1 || !bytes.Contains(out, []byte("BBSDEV.DRP")) {
					t.Fatalf("expected fatal startup exit 1, got %v: %s", err, out)
				}
				return
			}
			if err != nil {
				t.Fatalf("%v\n%s", err, out)
			}
			if scenario == "flush" && !bytes.Contains(out, []byte("café?after")) {
				t.Fatalf("expected flushed UTF-8 prompt before direct stdout write, got %q", out)
			}
			if _, err := os.Stat(filepath.Join(cmd.Dir, "done")); err != nil {
				t.Fatal("native exit bypassed cleanup")
			}
		})
	}
}

func lifecycle(t *testing.T, scenario string) {
	cfg := opendoors.Config{Local: true, Silent: true}
	if scenario == "legacy-file" || scenario == "legacy-missing" {
		cfg.DropFile = "door32.sys"
		if scenario == "legacy-file" {
			must(t, os.WriteFile(cfg.DropFile, []byte("0\n0\n0\nBBS\n17\nAda\nAlias\n10\n30\n1\n4\n"), 0600))
		} else {
			cfg.Node = 4
		}
		defer func() { must(t, os.WriteFile("done", nil, 0600)) }()
		must(t, cfg.Run(func(d *opendoors.Door) error {
			info, err := d.LaunchInfo()
			if err == nil && (!info.Local || info.Format != opendoors.DropNone) {
				t.Errorf("expected standalone, got %+v", info)
			}
			return err
		}))
		return
	}
	if scenario == "flush" {
		must(t, os.Unsetenv("OPENDOORS_LOCAL_DISPLAY"))
		cfg.EncodingErrors = opendoors.Replace
	}
	if err := cfg.Run(nil); !errors.Is(err, opendoors.ErrInvalidParameter) {
		t.Fatalf("nil callback: %v", err)
	}
	if scenario == "fatal" {
		cfg.Local = false
		cfg.Run(func(*opendoors.Door) error { return nil })
		t.Fatal("native startup returned")
	}
	if scenario == "race" {
		const n = 8
		start := make(chan struct{})
		results := make(chan error, n)
		for range n {
			go func() {
				<-start
				results <- cfg.Run(func(d *opendoors.Door) error { return d.Poll() })
			}()
		}
		close(start)
		wins := 0
		for range n {
			if err := <-results; err == nil {
				wins++
			} else if !errors.Is(err, opendoors.ErrAlreadyInitialized) {
				t.Fatal(err)
			}
		}
		if wins != 1 {
			t.Fatalf("got %d owners", wins)
		}
		if err := os.WriteFile("done", nil, 0600); err != nil {
			t.Fatal(err)
		}
		return
	}
	var expired opendoors.Door
	marker := errors.New("application")
	retry := func(*opendoors.Door) error { t.Fatal("second owner"); return nil }
	func() {
		if scenario == "panic" {
			defer func() {
				if recover() != marker {
					t.Fatal("lost panic")
				}
			}()
		}
		err := cfg.Run(func(d *opendoors.Door) error {
			expired = *d
			if err := cfg.Run(retry); !errors.Is(err, opendoors.ErrAlreadyInitialized) {
				t.Fatalf("overlapping claim: %v", err)
			}
			if err := d.Poll(); err != nil {
				t.Fatal(err)
			}
			switch scenario {
			case "panic":
				panic(marker)
			case "scope":
				return d.WithUnsolicitedOutputDisabled(func() error {
					return d.WithUnsolicitedOutputDisabled(d.Hangup)
				})
			case "flush":
				w := d.TextWriter()
				_, err := w.Write([]byte("café\xc3"))
				must(t, err)
				must(t, w.Flush())
				_, err = os.Stdout.WriteString("after")
				must(t, err)
			case "hangup":
				if err := d.Hangup(); err != nil {
					t.Fatal(err)
				}
				if err := d.Poll(); !errors.Is(err, opendoors.ErrSessionEnded) {
					t.Fatalf("poll after hangup: %v", err)
				}
			case "error":
				return marker
			}
			return nil
		})
		if scenario == "error" {
			if !errors.Is(err, marker) || errors.Is(err, opendoors.ErrInitialization) {
				t.Fatal(err)
			}
		} else if err != nil {
			t.Fatal(err)
		}
	}()
	if err := expired.Poll(); !errors.Is(err, opendoors.ErrSessionEnded) {
		t.Fatalf("expired copy: %v", err)
	}
	if err := cfg.Run(retry); !errors.Is(err, opendoors.ErrAlreadyInitialized) {
		t.Fatalf("retry: %v", err)
	}
	if err := os.WriteFile("done", nil, 0600); err != nil {
		t.Fatal(err)
	}
}
