package opendoors_test

import (
	"errors"
	"flag"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"testing"
	"time"

	od "github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

// Each helper runs in a clean directory with a single native session.
func isolated(t *testing.T, test, scenario string, bbsdev bool, fn func(*testing.T)) {
	t.Helper()
	if os.Getenv("OD_GO_CHILD") == test+"/"+scenario {
		fn(t)
		if err := os.WriteFile("completed", nil, 0600); err != nil {
			t.Fatal(err)
		}
		return
	}
	exe, err := os.Executable()
	if err != nil {
		t.Fatal(err)
	}
	cmd := exec.Command(exe, "-test.run=^"+test+"$/^"+scenario+"$", "-test.timeout=20s")
	cmd.Dir = t.TempDir()
	// V6 treats even an empty launcher variable as an explicit override.
	for _, env := range os.Environ() {
		key, _, _ := strings.Cut(env, "=")
		switch strings.ToUpper(key) {
		case "BBSDEV_DRP", "DOORDROP_INI", "TASK", "SBBSNNUM", "OPENDOORS_TELNET_BINARY":
			continue
		}
		cmd.Env = append(cmd.Env, env)
	}
	cmd.Env = append(cmd.Env, "OD_GO_CHILD="+test+"/"+scenario, "OPENDOORS_LOCAL_DISPLAY=off")
	// The Windows C runtime snapshots the launcher environment at startup.
	// The child writes the drop file once it knows its socket handle.
	if scenario == "doordrop" {
		cmd.Env = append(cmd.Env, "DOORDROP_INI="+filepath.Join(cmd.Dir, "Node.ini"))
	}
	if bbsdev {
		cmd.Env = append(cmd.Env, "BBSDEV_DRP="+filepath.Join(cmd.Dir, "BBSDEV.DRP"))
	}
	if output, err := cmd.CombinedOutput(); err != nil {
		t.Fatalf("%v\n%s", err, output)
	}
	if _, err := os.Stat(filepath.Join(cmd.Dir, "completed")); err != nil {
		t.Fatal("helper did not return")
	}
}

func TestExplicitDrop(t *testing.T) {
	isolated(t, "TestExplicitDrop", "override", false, func(t *testing.T) {
		data := "1.0\nlocal\n\nCaller\n42\n80\n25\nY\nN\n1.332\n\nIBM437\nen-US\nBBS\nHost\nSysop\n42\n7\nN\n"
		dir := strings.Repeat("p", 100)
		must(t, os.Mkdir(dir, 0700))
		path := filepath.Join(dir, "BbsDev.Drp")
		must(t, os.WriteFile(path, []byte(data), 0600))
		cfg := od.ConfigEx{Config: od.Config{Silent: true}, Overrides: od.LaunchOverrides{DropFile: path}}
		fs := flag.NewFlagSet("door", flag.ContinueOnError)
		cfg.RegisterFlags(fs)
		must(t, fs.Parse([]string{"--drop", "DOORDROP.INI"}))
		must(t, cfg.Run(func(d *od.Door) error {
			u, err := d.User()
			must(t, err)
			s, err := d.Settings()
			must(t, err)
			if s.Connection.DropFile != path {
				t.Fatal(s.Connection.DropFile)
			}
			if u.Name != "Caller" {
				t.Fatal(u.Name)
			}
			return nil
		}))
	})
}

func TestCaller(t *testing.T) {
	u := od.User{Name: "Caller"}
	if u.DisplayName() != "Caller" || (od.Terminal{}).Fits(0, 0) {
		t.Fatal("snapshot")
	}
	for _, scenario := range []string{"local", "door32", "gap", "bbsdev", "doordrop", "cleanup"} {
		t.Run(scenario, func(t *testing.T) {
			isolated(t, "TestCaller", scenario, scenario == "bbsdev", func(t *testing.T) { caller(t, scenario) })
		})
	}
}

func caller(t *testing.T, scenario string) {
	bad := od.Config{Program: "bad\x00"}
	if err := bad.Run(func(*od.Door) error { return nil }); !errors.Is(err, od.ErrInvalidParameter) {
		t.Fatal(err)
	}
	cfg := od.Config{Silent: true, Node: 8, Program: "App", Version: "1.2", Inactivity: &od.Inactivity{Timeout: 200 * time.Second, Warning: 17 * time.Second}}
	var path, data string
	switch scenario {
	case "local":
		cfg.Local = true
		cfg.MaxTime = 4 * time.Minute
		t.Setenv("BBSDEV_DRP", "ignored")
	case "door32":
		path = "door32.sys"
		data = "0\n0\n0\nBBS\n17\nFixture Caller\nFixture Alias\n42\n60\n1\n3\n"
		cfg.DropFile = path
	case "gap", "cleanup":
		path = "door.sys"
		lines := strings.Split(strings.Repeat("0\n", 30)+"0", "\n")
		for i, text := range map[int]string{0: "COM0:STDIO", 2: "8N1", 3: "3", 4: "N", 9: "Fixture Caller", 10: "Caf\x82", 11: "555-1212", 12: "555-1213", 13: "unused", 14: "42", 18: "60", 19: "GR", 20: "30", 23: "plain protocol", 24: "01-02-24", 25: "17"} {
			lines[i] = text
		}
		data = strings.Join(lines, "\n") + "\n"
		cfg.DropFile = path
		cfg.MaxTime = 45 * time.Minute
	case "doordrop":
		path = "Node.ini"
		data = "[file]\nFILE_TIME=2026-10-31T12:00:00\nFILE_UTF8=1\n[system]\nSYS_SOFTWARE=Host\nSYS_NAME=Café\nSYS_OP=Jörg\nSYS_NODE_NUM=3\n[comm]\nCOMM_TYPE=local\n[user]\nUSER_REALNAME=Renée\nUSER_ALIAS=猫\nUSER_KEY=Case-42\n[terminal]\nTERM_TYPE=ansi\n[x-sbbs]\nX_SBBS_LEVEL=42\n"
	case "bbsdev":
		path = "BBSDEV.DRP"
		data = "1.0\nlocal\n\nRenée\n🔑:42\n100\n33\nY\nN\n1.332\n\nIBM437\nen-US\nBBS 1.0\nThe Café\nJörg\n65535\n7\nN\n"
		cfg.DropFile = "missing.sys"
		cfg.Encoding = od.UTF8
	}
	if path != "" {
		if err := os.WriteFile(path, []byte(data), 0600); err != nil {
			t.Fatal(err)
		}
	}
	var saved od.User
	app := errors.New("application")
	err := cfg.Run(func(d *od.Door) error {
		u, err := d.User()
		if err != nil {
			return err
		}
		saved = u
		launch, err := d.LaunchInfo()
		must(t, err)
		sys, err := d.System()
		if err != nil {
			return err
		}
		_, _, _, err = d.PhysicalSize()
		must(t, err)
		_, _, err = d.ScreenGeneration()
		must(t, err)
		geometry, err := d.Geometry()
		must(t, err)
		term, err := d.Terminal()
		if err == nil && geometry.PageLength != term.Rows {
			t.Fatal("page length")
		}
		if err != nil {
			return err
		}
		left, err := d.TimeRemaining()
		if err != nil {
			return err
		}
		if !term.ANSI {
			t.Fatal("no ANSI", term)
		}
		if got, err := d.Inactivity(); err != nil || got != *cfg.Inactivity {
			t.Fatal(got, err)
		}
		if err := d.SetInactivity(od.Inactivity{}); err != nil {
			return err
		}
		if err := d.SetInactivity(od.Inactivity{Timeout: -time.Second}); !errors.Is(err, od.ErrInvalidParameter) {
			t.Fatal(err)
		}
		if got, err := d.Inactivity(); err != nil || got != (od.Inactivity{}) {
			t.Fatal(got, err)
		}
		switch scenario {
		case "local":
			if c, err := d.Connection(); err != nil || c != od.Local {
				t.Fatal(c, err)
			}
			if sys.Node != 8 || term.Columns != 80 || left.Duration != 4*time.Minute {
				t.Fatal(sys, term, left)
			}
		case "door32":
			if launch.HasSourceKey || launch.Format != od.DropDoor32 || !launch.Local || launch.SourceID != "17" || launch.SourceNumber != "17" {
				t.Fatal(launch)
			}
			if u.Name != "Fixture Caller" || u.Alias != "Fixture Alias" || u.Security != 42 || sys.Node != 3 || string(u.ID.Bytes()) != "17:Fixture Caller" || left.Duration != time.Hour {
				t.Fatal(u, sys, left)
			}
		case "doordrop":
			if launch.Format != od.DropDoorDrop || !launch.Local || launch.SourceID != "Case-42" || launch.SourceNumber != "" {
				t.Fatal(launch)
			}
			if u.Name != "Renée" || u.Alias != "猫" || string(u.ID.Bytes()) != "Case-42" || u.Security != 42 || sys.Name != "Café" {
				t.Fatal(u, sys)
			}
			settings, err := d.Settings()
			must(t, err)
			if settings.Connection.InfoType != od.DropDoorDrop || settings.Caller.Alias != u.Alias || settings.System.Name != sys.Name {
				t.Fatal(settings.Caller.Alias, settings.System.Name)
			}
			must(t, d.UpdateSettings(func(s *od.Settings) error {
				s.Caller.Alias = "東京"
				return nil
			}))
			updated, err := d.User()
			must(t, err)
			if updated.Alias != "東京" {
				t.Fatal(updated.Alias)
			}
		case "bbsdev":
			if !launch.HasSourceKey || launch.Format != od.DropBBSDev || !launch.Local || launch.SourceID != "🔑:42" || launch.SourceNumber != "" {
				t.Fatal(launch)
			}
			if u.Name != "Renée" || u.Alias != u.Name || string(u.NameBytes()) != "Renée" || u.Security != 65535 || string(u.ID.Bytes()) != "🔑:42" || sys.Name != "The Café" || sys.Sysop != "Jörg" || sys.Node != 7 || term.Rows != 33 || term.Columns != 100 || term.Encoding != od.CP437 || !left.AtMaximum {
				t.Fatal(u, sys, term, left)
			}
		case "gap":
			if u.Location != "Café" || term.Rows != 30 || left.Duration != 45*time.Minute {
				t.Fatal(u, term, left)
			}
			if err := d.SetTimeRemaining(32760 * time.Minute); !errors.Is(err, od.ErrInvalidParameter) {
				t.Fatal(err)
			}
		case "cleanup":
			if err := os.Remove(path); err != nil {
				return err
			}
			if err := os.Mkdir(path, 0700); err != nil {
				return err
			}
			return app
		}
		if err := d.SetTimeRemaining(time.Second); !errors.Is(err, od.ErrInvalidParameter) {
			t.Fatal(err)
		}
		if err := d.SetTimeRemaining(40 * time.Minute); err != nil {
			return err
		}
		if got, err := d.TimeRemaining(); err != nil || got.Duration != 40*time.Minute || got.AtMaximum {
			t.Fatal(got, err)
		}
		return nil
	})
	if scenario == "cleanup" {
		var op *od.OpError
		if !errors.Is(err, app) || !errors.As(err, &op) || op.Op != "shutdown" {
			t.Fatal(err)
		}
		return
	}
	if err != nil {
		t.Fatal(err)
	}
	if saved.Name == "" || !saved.ID.Valid() {
		t.Fatal(saved)
	}
	b := saved.NameBytes()
	b[0] = 0
	if saved.NameBytes()[0] == 0 {
		t.Fatal("borrowed caller name")
	}
	if path != "" {
		got, err := os.ReadFile(path)
		if err != nil {
			t.Fatal(err)
		}
		if scenario == "gap" {
			if strings.Split(strings.ReplaceAll(string(got), "\r\n", "\n"), "\n")[18] != "55" {
				t.Fatal("deduction lost")
			}
		} else if string(got) != data {
			t.Fatal("rewrote", path)
		}
	}
}

func TestInspectDropFile(t *testing.T) {
	path := filepath.Join(t.TempDir(), "DOOR32.SYS")
	save := func(account string) {
		t.Helper()
		if err := os.WriteFile(path, []byte("0\nunused\n0\nBBS\n"+account+"\nRen\x82e\nRealDeuce\n42\n50\n1\n7\n"), 0600); err != nil {
			t.Fatal(err)
		}
	}
	save("2147483648")
	if _, err := od.InspectDropFile(path, od.DropDoor32); !errors.Is(err, od.ErrInvalidParameter) || !strings.Contains(err.Error(), "account number") {
		t.Fatal(err)
	}
	save("2147483647")
	var problem *od.DropError
	if _, err := od.FindDropFile(filepath.Dir(path), od.DropDoor32); err != nil {
		t.Fatal(err)
	}
	if _, err := od.ReadDropFile(path+".missing", od.DropDoor32); !errors.As(err, &problem) || problem.Kind != od.DropMissing || !errors.Is(err, os.ErrNotExist) || problem.Path != path+".missing" {
		t.Fatalf("missing file: %v", err)
	}
	r, err := od.InspectDropFile(path, od.DropDoor32)
	if err != nil {
		t.Fatal(err)
	}
	if r.Name() != "Renée" || string(r.NameBytes()) != "Ren\x82e" || r.Number() != "2147483647" || r.Alias() != "RealDeuce" || r.Connection() != "local" {
		t.Fatal(r)
	}
	raw := r.NameBytes()
	raw[0] = 0
	if r.NameBytes()[0] != 'R' || r.Connection() != "local" {
		t.Fatal("mutable caller")
	}
	if _, ok := r.Handle(); ok || r.Transport() != od.TransportLocal {
		t.Fatal("local placeholder became an inherited handle")
	}
	if n, ok := r.BaudRate(); !ok || n != 0 {
		t.Fatal("lost zero baud")
	}
	saved, err := r.Source()
	if err != nil || *saved.Baud != "0" || saved.LocalDisplay != nil {
		t.Fatal(saved, err)
	}
	if err := (od.ConfigEx{Record: &od.DropRecord{}}).Validate(); !errors.Is(err, od.ErrInvalidParameter) {
		t.Fatal(err)
	}
}

func TestSDKGeometry(t *testing.T) {
	g := od.Geometry{Columns: 80, Rows: 25, PageLength: 23}
	if od.APIRevision < 3 || !g.Fits(80, 24) || g.Fits(0, 0) || g.Fits(80, 26) {
		t.Fatal(g)
	}
}

func TestStandaloneSetup(t *testing.T) {
	t.Run("socket", func(t *testing.T) {
		isolated(t, "TestStandaloneSetup", "socket", false, func(t *testing.T) {
			cfg := od.ConfigEx{Config: od.Config{Silent: true}, Overrides: od.LaunchOverrides{Mode: od.LaunchStandalone}}
			must(t, cfg.RunWith(od.Setup{BeforeInit: func(s *od.Settings) error { s.Connection.UseSocket = true; s.Connection.OpenHandle = 77; return nil }}, func(d *od.Door) error {
				s, err := d.Settings()
				if err == nil && (s.Connection.UseSocket || s.Connection.OpenHandle != 0) {
					t.Error("retained setup socket")
				}
				return err
			}))
		})
	})
}

func TestNativeArgumentCompanions(t *testing.T) {
	for _, scenario := range []string{"direct", "saved", "optout"} {
		t.Run(scenario, func(t *testing.T) {
			isolated(t, "TestNativeArgumentCompanions", scenario, false, func(t *testing.T) {
				fields := strings.Split(strings.Repeat("0\n", 52), "\n")
				fields[0], fields[3], fields[9], fields[18], fields[25] = "COM0:STDIO", "2", "Caller", "41", "17"
				if err := os.WriteFile("DOOR.SYS", []byte(strings.Join(fields, "\n")), 0600); err != nil {
					t.Fatal(err)
				}
				if err := os.WriteFile("USERINFO.DAT", []byte("short"), 0600); err != nil {
					t.Fatal(err)
				}
				c := od.ConfigEx{Config: od.Config{Silent: true, DropFile: "DOOR.SYS"}}
				if scenario == "saved" {
					r, err := od.InspectDropFile("DOOR.SYS", od.DropNone)
					if err != nil {
						t.Fatal(err)
					}
					c.Record, c.Config.DropFile = r, ""
				}
				setup := od.Setup{Arguments: []string{"-N", "4"}}
				if scenario == "optout" {
					setup.BeforeInit = func(s *od.Settings) error { s.Options.Disabled |= od.DisableWildcat; return nil }
				}
				started := false
				err := c.RunWith(setup, func(*od.Door) error { started = true; return nil })
				if scenario == "optout" {
					if err != nil || !started {
						t.Fatalf("disabled: %v", err)
					}
					return
				}
				var de *od.DropError
				if started || !errors.As(err, &de) || de.Kind != od.DropInvalid || filepath.Base(de.Path) != "USERINFO.DAT" {
					t.Fatalf("started %t: %v", started, err)
				}
			})
		})
	}
}

// The legacy code depends on whether the original file was available at
// startup. Both cases should identify the primary that blocked the update.
func TestStaleAccounting(t *testing.T) {
	for _, scenario := range []string{"before", "during"} {
		t.Run(scenario, func(t *testing.T) {
			isolated(t, "TestStaleAccounting", scenario, false, func(t *testing.T) {
				const path = "door.sys"
				fields := strings.Split(strings.Repeat("0\n", 52), "\n")
				fields[0], fields[3], fields[9], fields[18], fields[25] = "COM0:STDIO", "2", "Caller", "41", "17"
				must(t, os.WriteFile(path, []byte(strings.Join(fields, "\n")), 0600))
				original := "Station\nLOCAL\n8\nN\nN\n27\n" + strings.Repeat("0\n", 13)
				must(t, os.WriteFile("SYSINFO.DAT", []byte(original), 0600))
				record, err := od.InspectDropFile(path, od.DropNone)
				must(t, err)
				replace := func() { must(t, os.WriteFile(path, []byte("new primary"), 0600)) }
				if scenario == "before" {
					replace()
				}
				cfg := od.ConfigEx{Config: od.Config{Silent: true}, Record: record}
				err = cfg.Run(func(d *od.Door) error {
					if scenario == "during" {
						replace()
					}
					return d.SetTimeRemaining(26 * time.Minute)
				})
				info, ready := od.LastWritebackInfo()
				code, ok := od.LastWritebackError()
				if err == nil || !ready || !ok || code == 0 || info.Code != code || info.Issue != od.WritebackStale || info.Path != path || info.SystemError != 0 {
					t.Fatalf("shutdown %v, diagnostic %+v, code %d", err, info, code)
				}
				for name, want := range map[string]string{path: "new primary", "SYSINFO.DAT": original} {
					got, err := os.ReadFile(name)
					must(t, err)
					if string(got) != want {
						t.Errorf("changed %s", name)
					}
				}
			})
		})
	}
}
