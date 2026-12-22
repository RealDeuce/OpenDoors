package opendoors

import (
	"errors"
	"flag"
	"io"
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
	for _, input := range []string{"-d", "--drop=", "--node 0", "-n 65536", "--time -1", "-t 1441", "-t 1m", "--telnet-binary bad"} {
		if fs.Parse(strings.Fields(input)) == nil {
			t.Error("accepted", input)
		}
	}
	if !errors.Is(fs.Parse([]string{"--help"}), flag.ErrHelp) {
		t.Fatal("help")
	}
}

func TestValidation(t *testing.T) {
	for _, cfg := range []Config{
		{Program: "x\x00"}, {Version: "1"}, {Program: strings.Repeat("x", 40)},
		{DropFile: strings.Repeat("x", 60)}, {LogFile: strings.Repeat("y", 80)},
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
