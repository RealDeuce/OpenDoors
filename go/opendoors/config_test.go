package opendoors

import (
	"errors"
	"flag"
	"io"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"testing"
	"time"
)

func TestCP437(t *testing.T) {
	for i := range 256 {
		raw := string([]byte{byte(i)})
		s := decode437(raw)
		got, err := encode437(s, Strict)
		if err != nil || got != raw {
			t.Fatalf("round trip %d: %q %v", i, got, err)
		}
	}
	if decode437("\x82\xda\xc4\xbf") != "é┌─┐" {
		t.Fatal("incorrect high bytes")
	}
	for _, s := range []string{"☃", "\xff"} {
		if _, err := encode437(s, Strict); !errors.Is(err, ErrEncoding) {
			t.Error("accepted", s)
		}
		if got, err := encode437(s, Replace); got != "?" || err != nil {
			t.Fatal(got, err)
		}
	}
}

func TestLaunchFlags(t *testing.T) {
	if IsStreamSocket(^uintptr(0)) {
		t.Fatal("invalid socket")
	}
	var cfg Config
	fs := flag.NewFlagSet("door", flag.ContinueOnError)
	fs.SetOutput(io.Discard)
	title := fs.String("title", "", "")
	cfg.RegisterFlags(fs)
	if err := fs.Parse(strings.Fields("-l --drop door.sys -n 65535 --time 4 --title Quiz --telnet-binary rx --silent")); err != nil {
		t.Fatal(err)
	}
	if *title != "Quiz" || cfg.Local || !cfg.Silent || cfg.DropFile != "door.sys" || cfg.Node != 65535 || cfg.MaxTime != 4*time.Minute || cfg.TelnetBinary != BinaryReceive {
		t.Fatal(cfg)
	}
	if err := fs.Parse(strings.Fields("-d other --local -t 0 --node 2")); err != nil || !cfg.Local || cfg.DropFile != "" || cfg.MaxTime != 0 || cfg.Node != 2 {
		t.Fatal(cfg, err)
	}
	for _, input := range []string{"-d", "--drop=", "-n 65536", "--time -1", "-t 1441", "-t 1m", "--telnet-binary bad"} {
		if fs.Parse(strings.Fields(input)) == nil {
			t.Error("accepted", input)
		}
	}
	if !errors.Is(fs.Parse([]string{"--help"}), flag.ErrHelp) {
		t.Fatal("help")
	}
}

func TestNodeZero(t *testing.T) {
	var cfg Config
	fs := flag.NewFlagSet("door", flag.ContinueOnError)
	cfg.RegisterFlags(fs)
	if err := fs.Parse([]string{"--node", "0"}); err != nil || !cfg.Local {
		t.Fatal(cfg, err)
	}
	if err := (Config{Local: true, Node: 3}).Validate(); err != nil {
		t.Fatal(err)
	}
}

func TestLocalOverrides(t *testing.T) {
	for _, args := range []string{"--drop door32.sys --node 0", "--node 0 --drop door32.sys"} {
		var cfg ConfigEx
		fs := flag.NewFlagSet("door", flag.ContinueOnError)
		cfg.RegisterFlags(fs)
		if err := fs.Parse(strings.Fields(args)); err != nil {
			t.Fatal(err)
		}
		c, v, err := cfg.resolve()
		if err != nil || !c.Local || c.DropFile != "door32.sys" || v.Mode == LaunchStandalone || v.Node == nil || *v.Node != 0 {
			t.Fatal(c, v, err)
		}
	}
	cfg := ConfigEx{Overrides: LaunchOverrides{Node: new(uint16(0))}}
	fs := flag.NewFlagSet("door", flag.ContinueOnError)
	cfg.RegisterFlags(fs)
	if err := fs.Parse([]string{"--node", "4", "--socket", "7"}); err != nil {
		t.Fatal(err)
	}
	c, v, err := cfg.resolve()
	if err != nil || c.Local || c.Node != 1 || v.Socket != 7 {
		t.Fatal(c, v, err)
	}
}

func TestLauncherFlags(t *testing.T) {
	for _, args := range [][]string{{"--local=false"}, {"-l"}, {"--node", "0"}, {"-n", "3"}, {"-d", "other"}, {"--drop", "dir"}, {"--handle", "5"}, {"--socket", "5"}} {
		var cfg ConfigEx
		fs := flag.NewFlagSet("door", flag.ContinueOnError)
		cfg.RegisterFlags(fs)
		if err := fs.Parse(args); err != nil || !LauncherSpecified(fs) {
			t.Fatal(args, err)
		}
	}
	c := ConfigEx{Config: Config{Local: true, Node: 4}, Overrides: LaunchOverrides{Socket: 7, Username: "policy"}}
	fs := flag.NewFlagSet("door", flag.ContinueOnError)
	c.RegisterFlags(fs)
	fs.Bool("maintain", false, "")
	if err := fs.Parse([]string{"--maintain", "--username", "Alice", "--time", "0", "--time-left", "4", "--security", "0", "--silent=false", "--columns", "100", "--rows", "23"}); err != nil {
		t.Fatal(err)
	}
	if LauncherSpecified(fs) {
		t.Fatal("not a launcher")
	}
	v := c.LauncherFlags()
	if v.Username != "Alice" || v.Socket != 0 || v.Mode == LaunchStandalone || v.Node != nil || *v.Security != 0 || *v.MaxTime != 0 || *v.Silent {
		t.Fatal(v)
	}
	if err := fs.Parse([]string{"--node", "0", "--drop", "door.sys"}); err != nil {
		t.Fatal(err)
	}
	if !LauncherSpecified(fs) || v.Node != nil {
		t.Fatal("missing launcher or stale snapshot")
	}
	v = c.LauncherFlags()
	*v.Node, *v.Security, *v.MaxTime, *v.TimeLeft, *v.Silent, *v.Columns, *v.Rows = 2, 3, time.Minute, 0, true, 5, 6
	w := c.LauncherFlags()
	if *w.Node != 0 || *w.Security != 0 || *w.MaxTime != 0 || *w.TimeLeft != 4*time.Minute || *w.Silent || *w.Columns != 100 || *w.Rows != 23 || w.DropFile != "door.sys" {
		t.Fatal(w)
	}
}

func TestConfigEx(t *testing.T) {
	for _, mode := range []string{"off", "ansi", "avatar", "rip"} {
		var cfg ConfigEx
		fs := flag.NewFlagSet("door", flag.ContinueOnError)
		cfg.RegisterFlags(fs)
		if err := fs.Parse([]string{"--graphics", mode, "--columns", "65535", "--rows", "1"}); err != nil {
			t.Fatal(mode, err)
		}
	}
	if err := (ConfigEx{Overrides: LaunchOverrides{Graphics: GraphicsMode(255)}}).Validate(); err == nil {
		t.Fatal("accepted invalid graphics mode")
	}
	if err := (ConfigEx{Overrides: LaunchOverrides{Rows: new(uint16)}}).Validate(); err == nil {
		t.Fatal("accepted zero rows")
	}
	var remote ConfigEx
	flags := flag.NewFlagSet("door", flag.ContinueOnError)
	remote.RegisterFlags(flags)
	if err := flags.Parse(strings.Fields("--node 0 --handle 5")); err != nil {
		t.Fatal(err)
	}
	if c, v, err := remote.resolve(); err != nil || c.Local || c.Node != 1 || v.Handle != 5 {
		t.Fatal(c, v, err)
	}
	type launcher interface {
		RegisterFlags(*flag.FlagSet)
		Validate() error
		Run(func(*Door) error) error
		RunWith(Setup, func(*Door) error) error
	}
	for _, cfg := range []launcher{&Config{}, &ConfigEx{}} {
		fs := flag.NewFlagSet("door", flag.ContinueOnError)
		cfg.RegisterFlags(fs)
		if err := fs.Parse([]string{"--local"}); err != nil {
			t.Fatal(err)
		}
		if err := cfg.Validate(); err != nil {
			t.Fatal(err)
		}
	}
	for _, input := range []string{"--handle 0", "--socket -1", "--socket 18446744073709551616",
		"--handle 3 --socket 4", "--local --socket 3", "--time-left 32768", "--graphics bad",
		"--graphics on", "--graphics 0", "--graphics 1", "--graphics ascii", "--graphics ANSI",
		"--columns 0", "--rows 0", "--columns 65536", "--rows 65536",
		"--security 65536", "--username=", "--location " + strings.Repeat("é", 26)} {
		var cfg ConfigEx
		fs := flag.NewFlagSet("door", flag.ContinueOnError)
		fs.SetOutput(io.Discard)
		cfg.RegisterFlags(fs)
		if fs.Parse(strings.Fields(input)) == nil && cfg.Validate() == nil {
			t.Error("accepted", input)
		}
	}
}

func TestValidation(t *testing.T) {
	if err := (Config{DropFile: strings.Repeat("x", 160)}).Validate(); err != nil {
		t.Fatal(err)
	}
	for _, cfg := range []Config{
		{Program: "x\x00"}, {Version: "1"}, {Program: strings.Repeat("x", 40)},
		{DropFile: "bad\x00path"}, {LogFile: strings.Repeat("y", 80)},
		{Registry: "x\x00"}, {MaxTime: time.Second}, {MaxTime: -time.Minute},
		{MaxTime: 1441 * time.Minute}, {Inactivity: &Inactivity{Warning: time.Second}},
		{Inactivity: &Inactivity{Timeout: time.Nanosecond}},
		{Inactivity: &Inactivity{Timeout: 32768 * time.Second}},
		{Encoding: 255}, {EncodingErrors: 255}, {TelnetBinary: 255},
	} {
		if err := cfg.Validate(); !errors.Is(err, ErrInvalidParameter) {
			t.Errorf("%+v: %v", cfg, err)
		}
	}
	cfg := Config{Program: strings.Repeat("é", 39), Version: "☃"}
	if !errors.Is(cfg.Validate(), ErrEncoding) {
		t.Fatal("unrepresentable program version")
	}
	cfg.EncodingErrors = Replace
	cfg.Node = 42
	cfg.MaxTime = 24 * time.Hour
	cfg.Inactivity = &Inactivity{Timeout: 32767 * time.Second, Warning: time.Second}
	got, err := cfg.prepare()
	if err != nil || got.Program != strings.Repeat("\x82", 39) || got.Version != "?" || got.Node != 42 || got.Minutes != 1440 {
		t.Fatal(got, err)
	}
}

func TestLocalEncoding(t *testing.T) {
	unix := runtime.GOOS != "windows"
	for _, tc := range []struct {
		name, all, ctype, lang string
		wantUTF8               bool
	}{
		{"LC_ALL", "C.UTF-8", "C", "C", unix},
		{"LC_ALL overrides", "C", "C.UTF-8", "C.UTF-8", false},
		{"LC_CTYPE", "", "en_US.utf8", "C", unix},
		{"LC_CTYPE overrides", "", "en_US.ISO8859-1", "C.UTF-8", false},
		{"LANG", "", "", "en_CA.UtF-8@modifier", unix},
		{"bare codeset", "", "", "UTF-8", unix},
		{"modifier only", "", "", "C@UTF-8", false},
		{"unrelated codeset", "", "", "xx.NOTUTF-8", false},
		{"empty", "", "", "", false},
	} {
		t.Run(tc.name, func(t *testing.T) {
			t.Setenv("LC_ALL", tc.all)
			t.Setenv("LC_CTYPE", tc.ctype)
			t.Setenv("LANG", tc.lang)
			for _, test := range []struct {
				cfg       Config
				set, utf8 bool
			}{
				{Config{Local: true}, tc.wantUTF8, tc.wantUTF8},
				{Config{Local: true, Encoding: CP437}, true, false},
				{Config{Local: true, Encoding: UTF8}, true, true},
				{Config{}, false, false},
			} {
				got, err := test.cfg.prepare()
				if err != nil || got.SetEncoding != test.set || got.UTF8 != test.utf8 {
					t.Errorf("local=%t encoding=%d: set=%t UTF8=%t err=%v, want set=%t UTF8=%t",
						test.cfg.Local, test.cfg.Encoding, got.SetEncoding, got.UTF8, err, test.set, test.utf8)
				}
			}
		})
	}
}

func TestDirectLocalTelnet(t *testing.T) {
	file := filepath.Join(t.TempDir(), "DOOR32.SYS")
	if err := os.WriteFile(file, []byte("2\n7\n57600\nBBS\n17\nAda\nAda\n42\n60\n1\n3\n"), 0600); err != nil {
		t.Fatal(err)
	}
	cfg := ConfigEx{Config: Config{DropFile: file}, Overrides: LaunchOverrides{LocalStdio: true}}
	if !errors.Is(cfg.Validate(), ErrInvalidParameter) {
		t.Fatal("accepted local Telnet")
	}
	if runtime.GOOS != "windows" {
		cfg.Local = true
		if err := cfg.Validate(); err != nil {
			t.Fatalf("preflight inspected an ignored local default path: %v", err)
		}
		cfg.Overrides.Mode = LaunchDiscover
		if !errors.Is(cfg.Validate(), ErrInvalidParameter) {
			t.Fatal("discovery skipped the default Telnet path")
		}
		cfg.Overrides.Node = new(uint16)
		if err := cfg.Validate(); err != nil {
			t.Fatalf("node zero should ignore the default path: %v", err)
		}
		cfg.Overrides.DropFile = file
		if !errors.Is(cfg.Validate(), ErrInvalidParameter) {
			t.Fatal("node zero skipped the explicit Telnet path")
		}
	}
}

func TestExplicitLaunchPriority(t *testing.T) {
	for _, local := range []bool{false, true} {
		cfg := ConfigEx{Config: Config{Local: !local}}
		args := []string{"--local=false"}
		if local {
			args = []string{"--drop", "lower.sys"}
			cfg.Overrides.Mode = LaunchStandalone
		}
		fs := flag.NewFlagSet("door", flag.ContinueOnError)
		cfg.RegisterFlags(fs)
		if err := fs.Parse(args); err != nil {
			t.Fatal(err)
		}
		c, v, err := cfg.resolve()
		if err != nil || c.Local != local || v.DropFile != "" || c.DropFile != "" {
			t.Errorf("%v resolved to %+v %+v %v", args, c, v, err)
		}
	}
}

func TestLegacyLocalIgnoresDropFile(t *testing.T) {
	for _, node := range []uint16{0, 4} {
		for _, path := range []string{"door32.sys", "invalid\x00path"} {
			c, err := (Config{Local: true, Silent: true, Node: node, DropFile: path}).prepare()
			if err != nil || !c.Local || c.DropFile != "" {
				t.Errorf("node %d path %q prepared %q: %v", node, path, c.DropFile, err)
			}
		}
	}
}

func TestLaunchMode(t *testing.T) {
	cfg := ConfigEx{Config: Config{Local: true, DropFile: "default.sys"}}
	cfg.Overrides.Mode = LaunchDiscover
	if c, v, err := cfg.resolve(); err != nil || c.Local || c.DropFile != "default.sys" || v.Mode != LaunchDiscover {
		t.Fatalf("discovery: %+v %+v %v", c, v, err)
	}
	cfg.Overrides.Mode = LaunchInherit
	fs := flag.NewFlagSet("door", flag.ContinueOnError)
	cfg.RegisterFlags(fs)
	if err := fs.Parse([]string{"--local=false"}); err != nil || cfg.LauncherFlags().Mode != LaunchDiscover {
		t.Fatal(cfg.LauncherFlags(), err)
	}
	cfg.Overrides.Mode = LaunchStandalone
	if c, _, err := cfg.resolve(); err != nil || !c.Local || c.DropFile != "" {
		t.Fatalf("standalone: %+v %v", c, err)
	}
	for _, v := range []LaunchOverrides{{Mode: 99}, {Mode: LaunchStandalone, DropFile: "conflict"}, {Mode: LaunchStandalone, Socket: 7}, {Node: new(uint16), DropFile: "bad\x00path"}} {
		if err := (ConfigEx{Overrides: v}).Validate(); err == nil {
			t.Errorf("accepted %+v", v)
		}
	}
}

func TestLaunchPreflight(t *testing.T) {
	if runtime.GOOS == "windows" {
		t.Skip("Unix stream")
	}
	dir := t.TempDir()
	file := filepath.Join(dir, "DOOR32.SYS")
	if err := os.WriteFile(file, []byte("2\n7\n57600\nBBS\n17\nAda\nAda\n42\n60\n1\n3\n"), 0600); err != nil {
		t.Fatal(err)
	}
	rec, err := InspectDropFile(file, DropDoor32)
	if err != nil {
		t.Fatal(err)
	}
	t.Setenv("LC_ALL", "en_US.UTF-8")
	for _, node := range []*uint16{nil, new(uint16)} {
		cfg := ConfigEx{Config: Config{Local: true}, Record: rec, Overrides: LaunchOverrides{Node: node}}
		c, _, err := cfg.resolve()
		if err != nil || c.Local {
			t.Errorf("saved remote record inherited local defaults: %+v %v", c, err)
		}
	}
	env := filepath.Join(dir, "nonstandard.dat")
	t.Setenv("BBSDEV_DRP", env)
	cfg := ConfigEx{Config: Config{DropFile: file}, Overrides: LaunchOverrides{LocalStdio: true}}
	for _, method := range []string{"stdio\n", "socket\n7"} {
		if err := os.WriteFile(env, []byte("1.0\n"+method+"\nCaller\nkey\n80\n25\nY\nN\n1.332\n\nIBM437\nen-US\nFixture BBS\nTest Board\nTest Sysop\n90\n1\nN\n"), 0600); err != nil {
			t.Fatal(err)
		}
		if method == "stdio\n" {
			if err := cfg.Validate(); err != nil {
				t.Errorf("stdio environment should win: %v", err)
			}
			cfg.Overrides.DropFile = file
			if !errors.Is(cfg.Validate(), ErrInvalidParameter) {
				t.Error("explicit path should win")
			}
			cfg.Overrides.DropFile = ""
		} else {
			cfg.DropFile = ""
			if !errors.Is(cfg.Validate(), ErrInvalidParameter) {
				t.Error("missed environment socket")
			}
		}
	}
}

func TestCompanionPreflight(t *testing.T) {
	dir := t.TempDir()
	file := filepath.Join(dir, "DOOR.SYS")
	fields := strings.Split(strings.Repeat("0\n", 52), "\n")
	fields[0], fields[3], fields[9], fields[18], fields[25] = "COM0:STDIO", "2", "Caller", "41", "17"
	if err := os.WriteFile(file, []byte(strings.Join(fields, "\n")), 0600); err != nil {
		t.Fatal(err)
	}
	bad := filepath.Join(dir, "SYSINFO.DAT")
	if err := os.WriteFile(bad, []byte("short"), 0600); err != nil {
		t.Fatal(err)
	}
	r, err := InspectDropFile(file, DropNone)
	if err != nil {
		t.Fatal(err)
	}
	for _, cfg := range []ConfigEx{{Record: r}, {Overrides: LaunchOverrides{DropFile: file}}} {
		var e *DropError
		if err := cfg.Validate(); !errors.As(err, &e) || e.Kind != DropInvalid || e.Path != bad {
			t.Fatal(err)
		}
	}
}
