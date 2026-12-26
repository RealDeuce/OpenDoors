package opendoors

import (
	"cmp"
	"flag"
	"runtime"
	"strconv"
	"strings"
	"time"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// ConfigEx retains Config defaults and tracks portable flags separately.
// Overrides take precedence over flags, regardless of registration order.
type ConfigEx struct {
	Config
	Overrides LaunchOverrides
	// Record supplies an inspected caller in place of drop-file discovery.
	Record *DropRecord
	args   LaunchOverrides
}

// GraphicsMode selects the terminal protocols for a session.
type GraphicsMode uint8

const (
	GraphicsDefault GraphicsMode = iota // Inherit the launcher or application defaults.
	GraphicsOff
	GraphicsANSI
	GraphicsAvatar // AVATAR with ANSI support.
	GraphicsRIP    // RIP with ANSI support.
)

// LaunchMode chooses how to obtain a caller, independently of transport.
type LaunchMode uint8

const (
	LaunchInherit    LaunchMode = iota // Keep the lower-priority choice.
	LaunchDiscover                     // Allow caller discovery, including a local BBS caller.
	LaunchStandalone                   // Ignore lower-priority paths and inherited connections.
)

// LaunchOverrides describes explicit startup choices. Nil pointers, empty
// strings and zero identifiers inherit the corresponding lower-priority value.
// A socket is adopted by OpenDoors. A device handle stays with its owner.
type LaunchOverrides struct {
	_                           struct{}
	Username, Location, BBSName string
	Security                    *uint16
	Columns, Rows               *uint16
	TimeLeft, MaxTime           *time.Duration
	Graphics                    GraphicsMode
	Silent                      *bool
	Handle, Socket              uintptr
	Mode                        LaunchMode
	LocalStdio                  bool // Classify Unix stdio as local without discarding the caller.
	DropFile                    string
	Node                        *uint16
	Encoding                    Encoding
	TelnetBinary                TelnetBinary
}

// LauncherSpecified reports whether a parsed OpenDoors flag set included
// a local, node, drop, handle or socket option, including short aliases.
// Presentation flags and application defaults do not select a launcher.
func LauncherSpecified(fs *flag.FlagSet) bool {
	var specified bool
	fs.Visit(func(f *flag.Flag) {
		switch f.Name {
		case "local", "l", "node", "n", "drop", "d", "handle", "socket":
			specified = true
		}
	})
	return specified
}

func copyOption[T any](p *T) *T {
	if p == nil {
		return nil
	}
	return new(*p)
}

// LauncherFlags returns a detached copy of the accepted portable flags.
// Config defaults, inspected records and programmatic Overrides are excluded.
func (c ConfigEx) LauncherFlags() LaunchOverrides {
	v := c.args
	v.Node = copyOption(v.Node)
	v.Security = copyOption(v.Security)
	v.Columns = copyOption(v.Columns)
	v.Rows = copyOption(v.Rows)
	v.MaxTime = copyOption(v.MaxTime)
	v.TimeLeft = copyOption(v.TimeLeft)
	v.Silent = copyOption(v.Silent)
	return v
}

// RegisterFlags registers Config's flags and the extended launcher options.
func (c *ConfigEx) RegisterFlags(fs *flag.FlagSet) {
	cfg := &c.args
	var base Config
	base.registerFlags(fs, cfg)
	for _, f := range []struct {
		name, help string
		dest       *string
	}{
		{"username", "caller name", &cfg.Username},
		{"bbs-name", "BBS name", &cfg.BBSName},
		{"location", "caller location", &cfg.Location},
	} {
		fs.Func(f.name, f.help, func(s string) error {
			if s == "" || strings.IndexByte(s, 0) >= 0 {
				return ErrInvalidParameter
			}
			*f.dest = s
			return nil
		})
	}
	for _, f := range []struct {
		name, help string
		dest       **uint16
		min        uint64
	}{
		{"security", "caller security level (0-65535)", &cfg.Security, 0},
		{"columns", "terminal columns (1-65535)", &cfg.Columns, 1},
		{"rows", "terminal rows (1-65535)", &cfg.Rows, 1},
	} {
		fs.Func(f.name, f.help, func(s string) error {
			n, err := strconv.ParseUint(s, 10, 16)
			if err != nil || n < f.min {
				return ErrInvalidParameter
			}
			*f.dest = new(uint16(n))
			return nil
		})
	}
	fs.Func("time-left", "remaining minutes before the door time cap", func(s string) error {
		n, err := strconv.ParseUint(s, 10, 15)
		if err != nil {
			return ErrInvalidParameter
		}
		cfg.TimeLeft = new(time.Duration(n) * time.Minute)
		return nil
	})
	fs.Func("graphics", "terminal graphics (off, ansi, avatar or rip)", func(s string) error {
		switch s {
		case "off":
			cfg.Graphics = GraphicsOff
		case "ansi":
			cfg.Graphics = GraphicsANSI
		case "avatar":
			cfg.Graphics = GraphicsAvatar
		case "rip":
			cfg.Graphics = GraphicsRIP
		default:
			return ErrInvalidParameter
		}
		return nil
	})
	fs.BoolFunc("cp437-utf8", "convert CP437 output to UTF-8", func(s string) error {
		on, err := strconv.ParseBool(s)
		if err != nil {
			return err
		}
		cfg.Encoding = CP437
		if on {
			cfg.Encoding = UTF8
		}
		return nil
	})
	for _, name := range []string{"handle", "socket"} {
		fs.Func(name, "inherited "+name+" number", func(s string) error {
			n, err := strconv.ParseUint(s, 10, strconv.IntSize)
			if err != nil || n == 0 {
				return ErrInvalidParameter
			}
			next := *cfg
			if name == "socket" {
				next.Socket = uintptr(n)
			} else {
				next.Handle = uintptr(n)
			}
			if err := next.validateConnection(); err != nil {
				return err
			}
			*cfg = next
			return nil
		})
	}
}

func (cfg LaunchOverrides) validateConnection() error {
	if cfg.Handle != 0 && cfg.Socket != 0 || cfg.Handle == ^uintptr(0) || cfg.Socket == ^uintptr(0) ||
		runtime.GOOS != "windows" && (cfg.Handle >= 1024 || cfg.Socket > 0x7fffffff) {
		return ErrInvalidParameter
	}
	return nil
}

func (v LaunchOverrides) validate() error {
	if v.Columns != nil && *v.Columns == 0 || v.Rows != nil && *v.Rows == 0 {
		return ErrInvalidParameter
	}
	if v.Graphics > GraphicsRIP || v.Mode > LaunchStandalone || v.Mode == LaunchStandalone && (v.Handle != 0 || v.Socket != 0 || v.DropFile != "") {
		return ErrInvalidParameter
	}
	if d := v.TimeLeft; d != nil && (*d < 0 || *d > 32767*time.Minute || *d%time.Minute != 0) {
		return ErrInvalidParameter
	}
	return v.validateConnection()
}

func (cfg ConfigEx) resolve() (Config, LaunchOverrides, error) {
	if cfg.Record != nil && cfg.Record.record == nil {
		return Config{}, LaunchOverrides{}, ErrInvalidParameter
	}
	c, v, o := cfg.Config, cfg.args, cfg.Overrides
	for _, source := range []LaunchOverrides{v, o} {
		if err := source.validate(); err != nil {
			return c, v, err
		}
	}
	if o.Mode == LaunchStandalone {
		v.Mode, v.Socket, v.Handle, v.DropFile = LaunchStandalone, 0, 0, ""
	} else if o.Mode == LaunchDiscover || o.DropFile != "" || o.Socket != 0 || o.Handle != 0 {
		v.Mode = LaunchDiscover
	}
	v.Node = cmp.Or(o.Node, v.Node)
	if o.Socket != 0 || o.Handle != 0 {
		v.Socket, v.Handle = o.Socket, o.Handle
	}
	v.DropFile = cmp.Or(o.DropFile, v.DropFile)
	v.LocalStdio = o.LocalStdio
	if cfg.Record != nil && v.Mode == LaunchStandalone {
		return c, v, ErrInvalidParameter
	}
	if v.Node != nil && *v.Node == 0 && (v.Socket != 0 || v.Handle != 0) {
		v.Node = new(uint16(1))
	}
	v.Username = cmp.Or(o.Username, v.Username)
	v.Location = cmp.Or(o.Location, v.Location)
	v.BBSName = cmp.Or(o.BBSName, v.BBSName)
	v.Security = cmp.Or(o.Security, v.Security)
	v.Columns = cmp.Or(o.Columns, v.Columns)
	v.Rows = cmp.Or(o.Rows, v.Rows)
	v.Graphics = cmp.Or(o.Graphics, v.Graphics)
	v.TimeLeft = cmp.Or(o.TimeLeft, v.TimeLeft)
	v.MaxTime = cmp.Or(o.MaxTime, v.MaxTime)
	v.Silent = cmp.Or(o.Silent, v.Silent)
	v.Encoding = cmp.Or(o.Encoding, v.Encoding)
	v.TelnetBinary = cmp.Or(o.TelnetBinary, v.TelnetBinary)

	if v.Mode == LaunchStandalone || v.Node != nil && *v.Node == 0 {
		c.Local = true
	} else if v.Mode == LaunchDiscover || v.DropFile != "" || v.Socket != 0 || v.Handle != 0 {
		c.Local = false
	}
	if cfg.Record != nil {
		c.Local = false
	}
	if c.Local {
		// Only an explicit path can supply a caller for local node zero.
		c.DropFile = v.DropFile
	} else {
		c.DropFile = cmp.Or(v.DropFile, c.DropFile)
	}
	if v.LocalStdio {
		method := cfg.Record.Transport()
		if cfg.Record == nil && (!c.Local || c.DropFile != "") && v.Handle == 0 &&
			!native.LocalStdioCompatible(c.DropFile, v.DropFile != "") {
			return c, v, ErrInvalidParameter
		}
		if runtime.GOOS == "windows" || v.Socket != 0 || (v.Handle == 0 && (method == TransportTelnet || method == TransportSocket)) {
			return c, v, ErrInvalidParameter
		}
	}
	if v.Node != nil {
		c.Node = *v.Node
	}
	c.Encoding = cmp.Or(v.Encoding, c.Encoding)
	c.TelnetBinary = cmp.Or(v.TelnetBinary, c.TelnetBinary)
	if v.Silent != nil {
		c.Silent = *v.Silent
	}
	if v.MaxTime != nil {
		c.MaxTime = *v.MaxTime
	}
	for _, field := range []struct {
		text  string
		limit int
	}{
		{v.Username, 35}, {v.Location, 25}, {v.BBSName, 39},
	} {
		text, err := encode437(field.text, c.EncodingErrors)
		if err != nil {
			return c, v, err
		}
		if len(text) > field.limit || strings.IndexByte(text, 0) >= 0 {
			return c, v, ErrInvalidParameter
		}
	}
	// A local node can still take caller data from an explicit path.
	setup := c
	if v.DropFile != "" {
		setup.Local = false
	}
	return c, v, setup.Validate()
}

// Validate checks the resolved values before claiming the process.
func (cfg ConfigEx) Validate() error {
	c, v, err := cfg.resolve()
	if err != nil {
		return err
	}
	var record *native.Record
	if cfg.Record != nil {
		record = cfg.Record.record
	}
	return checkCompanions(record, c.DropFile, v.DropFile != "")
}

// Run starts a session using the resolved launcher settings.
func (cfg ConfigEx) Run(fn func(*Door) error) error {
	return cfg.RunWith(Setup{}, fn)
}

// RunWith applies explicit choices after setup defaults and native arguments.
func (cfg ConfigEx) RunWith(options Setup, fn func(*Door) error) error {
	c, v, err := cfg.resolve()
	if err != nil {
		return err
	}
	// A supplied file may resolve node zero to a remote caller. Keep the
	// explicit node override without applying local-only startup defaults.
	if v.DropFile != "" {
		c.Local = false
	}
	var record *native.Record
	if cfg.Record != nil {
		record = cfg.Record.record
	}
	return c.runWith(options, fn, &v, record)
}

func (v LaunchOverrides) apply(policy EncodingErrors) error {
	var mask uint16
	err := updateSettings(policy, true, func(s *Settings) error {
		if v.LocalStdio {
			s.Options.Disabled |= DisableRemoteStdio
		}
		if v.Mode == LaunchStandalone {
			mask |= native.OverrideLocal
			s.Connection.OpenHandle = 0
			s.Connection.UseSocket = false
		}
		if v.DropFile != "" {
			mask |= native.OverrideDrop
			s.Connection.DropFile = v.DropFile
		}
		if v.Node != nil {
			mask |= native.OverrideNode
			s.Connection.Node = *v.Node
		}
		if v.Silent != nil {
			mask |= native.OverrideSilent
			s.Options.SilentMode = *v.Silent
		}
		if v.MaxTime != nil {
			mask |= native.OverrideTime
			s.Options.MaxMinutes = uint16(*v.MaxTime / time.Minute)
		}
		if v.Encoding != DefaultEncoding {
			mask |= native.OverrideEncoding
			s.Connection.UTF8 = v.Encoding == UTF8
		}
		if v.Handle != 0 || v.Socket != 0 {
			mask |= native.OverrideConnection
			s.Connection.OpenHandle = cmp.Or(v.Handle, v.Socket)
			s.Connection.UseSocket = v.Socket != 0
			s.Caller.Minutes = 60
			s.Caller.ANSI = 1
		}
		if v.Username != "" {
			mask |= native.OverrideUsername
			s.Caller.Name = v.Username
		}
		if v.Location != "" {
			mask |= native.OverrideLocation
			s.Caller.Location = v.Location
		}
		if v.BBSName != "" {
			mask |= native.OverrideBbsname
			s.System.Name = v.BBSName
		}
		if v.Columns != nil {
			mask |= native.OverrideColumns
			s.Caller.ScreenWidth = *v.Columns
		}
		if v.Rows != nil {
			mask |= native.OverrideRows
			s.Caller.ScreenLength = *v.Rows
		}
		if v.Security != nil {
			mask |= native.OverrideSecurity
			s.Caller.Security = *v.Security
		}
		if v.TimeLeft != nil {
			mask |= native.OverrideTimeleft
			s.Caller.Minutes = int16(*v.TimeLeft / time.Minute)
		}
		if v.Graphics != GraphicsDefault {
			mask |= native.OverrideGraphics
			s.Caller.ANSI, s.Caller.Avatar, s.Caller.RIP = 0, 0, 0
			if v.Graphics != GraphicsOff {
				s.Caller.ANSI = 1
			}
			switch v.Graphics {
			case GraphicsAvatar:
				s.Caller.Avatar = 1
			case GraphicsRIP:
				s.Caller.RIP = 1
			}
		}
		return nil
	})
	if err != nil {
		return err
	}
	if v.TelnetBinary != BinaryDefault {
		mode := v.TelnetBinary
		if code := native.SetBinary(mode == BinaryReceive || mode == BinaryBoth, mode == BinaryTransmit || mode == BinaryBoth); code != 0 {
			return failure("Telnet fallback", code)
		}
	}
	if mask == 0 {
		return nil
	}
	return failure("launcher overrides", native.SetOverrides(mask))
}
