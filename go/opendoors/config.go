package opendoors

import (
	"cmp"
	"flag"
	"fmt"
	"os"
	"runtime"
	"strconv"
	"strings"
	"time"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// TelnetBinary selects the inherited BINARY directions from the door's perspective.
// Setting it supplies a fallback and does not negotiate with the peer.
type TelnetBinary uint8

const (
	BinaryDefault TelnetBinary = iota
	BinaryNone
	BinaryReceive
	BinaryTransmit
	BinaryBoth
)

// Inactivity uses whole seconds. A zero policy disables inactivity checks.
type Inactivity struct {
	Warning time.Duration // Time before expiry at which to warn.
	Timeout time.Duration
}

// Config supplies defaults before the single session. The zero value
// uses native launcher discovery. Local mode ignores drop files.
type Config struct {
	Program, Version string
	Local, Silent    bool
	Notifications    bool // Queue events and take over display of native time warnings.
	DropFile         string
	Node             uint16        // Zero leaves node selection to the launcher.
	MaxTime          time.Duration // Whole minutes up to 24 hours. Zero removes the cap.
	Inactivity       *Inactivity   // Nil preserves native defaults.
	Encoding         Encoding      // DefaultEncoding follows the character locale in Unix local mode.
	EncodingErrors   EncodingErrors
	TelnetBinary     TelnetBinary
	LogFile          string
	Registry         string
}

// RegisterFlags adds portable launcher options to fs. The caller parses
// its arguments. The last local or drop option wins.
func (cfg *Config) RegisterFlags(fs *flag.FlagSet) {
	local := func(arg string) error {
		v, err := strconv.ParseBool(arg)
		if err != nil {
			return err
		}
		cfg.Local = v
		if v {
			cfg.DropFile = ""
		}
		return nil
	}
	drop := func(arg string) error {
		if arg == "" {
			return ErrInvalidParameter
		}
		cfg.Local = false
		cfg.DropFile = arg
		return nil
	}
	node := func(arg string) error {
		n, err := strconv.ParseUint(arg, 10, 16)
		if err != nil || n == 0 {
			return ErrInvalidParameter
		}
		cfg.Node = uint16(n)
		return nil
	}
	limit := func(arg string) error {
		n, err := strconv.ParseUint(arg, 10, 16)
		if err != nil || n > 1440 {
			return ErrInvalidParameter
		}
		cfg.MaxTime = time.Duration(n) * time.Minute
		return nil
	}
	for _, name := range []string{"local", "l"} {
		fs.BoolFunc(name, "ignore launcher records and run locally", local)
	}
	for _, name := range []string{"drop", "d"} {
		fs.Func(name, "drop file or directory", drop)
	}
	for _, name := range []string{"node", "n"} {
		fs.Func(name, "default node number", node)
	}
	for _, name := range []string{"time", "t"} {
		fs.Func(name, "session limit in minutes", limit)
	}
	fs.BoolVar(&cfg.Silent, "silent", cfg.Silent, "suppress the name prompt and local presentation")
	fs.Func("telnet-binary", "inherited BINARY mode (none, rx, tx, both)", func(arg string) error {
		switch arg {
		case "none":
			cfg.TelnetBinary = BinaryNone
		case "rx":
			cfg.TelnetBinary = BinaryReceive
		case "tx":
			cfg.TelnetBinary = BinaryTransmit
		case "both":
			cfg.TelnetBinary = BinaryBoth
		default:
			return ErrInvalidParameter
		}
		return nil
	})
}

func (i Inactivity) validate() error {
	if i.Warning < 0 || i.Warning > i.Timeout || i.Timeout > 32767*time.Second ||
		i.Warning%time.Second != 0 || i.Timeout%time.Second != 0 {
		return fmt.Errorf("inactivity: %w", ErrInvalidParameter)
	}
	return nil
}

// Validate checks settings without claiming the process or reading a drop file.
func (cfg Config) Validate() error {
	_, err := cfg.prepare()
	return err
}

func (cfg Config) prepare() (native.Config, error) {
	var c native.Config
	if cfg.Encoding > UTF8 || cfg.EncodingErrors > Replace || cfg.TelnetBinary > BinaryBoth ||
		(cfg.Program == "" && cfg.Version != "") || cfg.MaxTime < 0 || cfg.MaxTime > 24*time.Hour ||
		cfg.MaxTime%time.Minute != 0 {
		return c, ErrInvalidParameter
	}
	if cfg.Inactivity != nil {
		if err := cfg.Inactivity.validate(); err != nil {
			return c, err
		}
	}
	var err error
	c.Program, err = encode437(cfg.Program, cfg.EncodingErrors)
	if err != nil {
		return c, err
	}
	c.Version, err = encode437(cfg.Version, cfg.EncodingErrors)
	if err != nil {
		return c, err
	}
	c.Local, c.Silent = cfg.Local, cfg.Silent
	c.Notifications = cfg.Notifications
	if !cfg.Local {
		c.DropFile = cfg.DropFile
	}
	c.LogFile, c.Registry = cfg.LogFile, cfg.Registry
	for _, field := range []struct {
		name, value string
		limit       int
		path        bool
	}{
		{"program", c.Program, 39, false}, {"version", c.Version, 39, false},
		{"drop file", c.DropFile, 59, true}, {"log file", c.LogFile, 79, true}, {"registry", c.Registry, 0, true},
	} {
		if strings.IndexByte(field.value, 0) >= 0 || field.limit > 0 && len(field.value) > field.limit {
			return c, fmt.Errorf("%s: %w", field.name, ErrInvalidParameter)
		}
		if field.path && runtime.GOOS == "windows" {
			for _, r := range field.value {
				if r > 127 {
					return c, fmt.Errorf("%s: %w", field.name, ErrEncoding)
				}
			}
		}
	}
	c.Node = cfg.Node
	c.Minutes = uint16(cfg.MaxTime / time.Minute)
	// Local mode disables drop files, which also skips V6's locale check.
	// Read the character locale without changing the process-wide C locale.
	if cfg.Local && cfg.Encoding == DefaultEncoding && runtime.GOOS != "windows" {
		locale := cmp.Or(os.Getenv("LC_ALL"), os.Getenv("LC_CTYPE"), os.Getenv("LANG"))
		locale, _, _ = strings.Cut(locale, "@")
		codeset := locale[strings.LastIndexByte(locale, '.')+1:]
		if strings.EqualFold(codeset, "UTF-8") || strings.EqualFold(codeset, "UTF8") {
			cfg.Encoding = UTF8
		}
	}
	c.SetEncoding = cfg.Encoding != DefaultEncoding
	c.UTF8 = cfg.Encoding == UTF8
	c.SetBinary = cfg.TelnetBinary != BinaryDefault
	c.Receive = cfg.TelnetBinary == BinaryReceive || cfg.TelnetBinary == BinaryBoth
	c.Transmit = cfg.TelnetBinary == BinaryTransmit || cfg.TelnetBinary == BinaryBoth
	return c, nil
}
