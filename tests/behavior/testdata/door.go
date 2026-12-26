// A separate program so the audit uses only the exported Go API.
package main

import (
	"errors"
	"flag"
	"fmt"
	"os"
	"slices"
	"time"

	od "github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

func check(err error) {
	if err != nil {
		panic(err)
	}
}

func value[T any](v T, err error) T {
	check(err)
	return v
}

func bit(b bool) int {
	if b {
		return 1
	}
	return 0
}

func main() {
	scenario := os.Getenv("CASE")
	var cfg od.ConfigEx
	cfg.RegisterFlags(flag.CommandLine)
	flag.Parse()
	if scenario == "reject" {
		return
	}
	if scenario == "registry" {
		cfg.Registry = "nodes.syn"
	}
	if scenario == "lost" {
		security := uint16(18)
		cfg.Overrides.Security = &security
	}
	var setup od.Setup
	if scenario == "stdio" {
		setup.Port = new(uint8)
	}
	if scenario == "native" {
		if !slices.Equal(value(od.SplitCommandLine("-MAXTIME \"two words\"")), []string{"-MAXTIME", "\"two", "words\""}) {
			panic("unexpected Unix command line splitting")
		}
		setup.Arguments = []string{"-MAXTIME", "6"}
	}
	if scenario == "config" {
		setup.ConfigFile = "door.cfg"
	}
	check(cfg.RunWith(setup, func(d *od.Door) error {
		if _, ok := d.ExitInfo(); ok || !value(d.Settings()).Options.SilentMode {
			panic("unexpected initial state")
		}
		if value(d.Settings()).Connection.UseSocket != (scenario != "notify" && scenario != "stdio" && scenario != "handle") {
			panic("wrong inherited connection type")
		}
		for _, silent := range []bool{false, true} {
			check(d.SetSilent(silent))
			if value(d.Settings()).Options.SilentMode != silent {
				panic("silent mode")
			}
		}
		u, s, t := value(d.User()), value(d.System()), value(d.Terminal())
		fmt.Fprintf(os.Stderr, "@open %s|%s|%s|%d|%d|%d|%d|%d%d%d|%d\n",
			u.Name, u.Location, s.Name, u.Security, s.Node, t.Columns, t.Rows,
			bit(t.ANSI), bit(value(d.Settings()).Caller.Avatar != 0), bit(t.RIP != 0),
			value(d.TimeRemaining()).Duration/time.Minute)
		if scenario == "registry" {
			err := d.WithReservation("Players", 0, func() error { return nil })
			if !errors.Is(err, od.ErrTimeout) {
				panic(fmt.Sprintf("reservation: %v", err))
			}
		}
		if scenario == "lines" {
			_, ok, err := d.ReadEventUntil(value(d.Elapsed()))
			check(err)
			if ok {
				panic("unexpected input")
			}
		}
		if scenario == "identity" {
			fmt.Fprintf(os.Stderr, "@identity %s|%s|%s\n", u.ID.Bytes(), u.NameBytes(), u.Alias)
			check(d.UpdateSettings(func(settings *od.Settings) error {
				settings.Keys.MoreTime, settings.Keys.LessTime = 0, 0
				return nil
			}))
			k := value(d.Settings()).Keys
			if k.MoreTime != 0 || k.LessTime != 0 {
				panic("key mapping")
			}
		}
		if scenario == "bbsdev" {
			fmt.Fprintf(os.Stderr, "@key %s\n", u.ID.Bytes())
			if value(d.WriteRaw([]byte("雪"), time.Second)) != 3 {
				panic("short write")
			}
		}
		if scenario == "plain" && !errors.Is(d.SetColor(od.Yellow, od.Black), od.ErrNoANSI) {
			panic("plain color")
		}
		if scenario == "gap" {
			check(d.SetColor(od.Yellow, od.Black))
		}
		if scenario == "legacy" {
			if value(d.Settings()).Connection.DropFile != os.Getenv("EXPECT_PATH") || value(d.Connection()) != od.Connected {
				panic("launcher path or carrier")
			}
			od.NotifyHangup()
			if value(d.Connection()) != od.Connected || !value(d.SetUnsolicitedOutput(false)) || value(d.SetUnsolicitedOutput(false)) {
				panic("socket hangup or suppression")
			}
			check(d.ResetInactivity())
			check(d.Sleep(time.Millisecond))
		}
		if scenario == "stdio" {
			if value(d.LocalDisplayIsTTY()) || value(d.DetectTerminal()).ANSI {
				panic("local terminal")
			}
		}
		if scenario == "telnet" {
			info, ok, err := d.TelnetBinary()
			check(err)
			if !ok || info.Mode != od.BinaryBoth || info.Reported {
				panic("fallback")
			}
			if value(d.WriteRaw([]byte{13, 255}, time.Second)) != 2 {
				panic("short write")
			}
		}
		if scenario == "events" {
			var op *od.OpError
			if !errors.As(d.SetDTR(true), &op) || op.NativeCode != 8 {
				panic("socket DTR")
			}
			for _, enabled := range []bool{false, true} {
				check(d.SetEightBit(enabled))
				if value(d.EightBit()) != enabled {
					panic("eight bit")
				}
			}
			check(d.ClearInput())
			if value(d.KeyPending()) {
				panic("unexpected typeahead")
			}
		}
		check(d.Print("Renée `%> "))
		if scenario == "edit" {
			field, action, err := d.EditField(od.Field{Row: 2, Format: "??????", Value: "old", Normal: 7, Highlight: 14, Blank: '*', Options: od.Password | od.AllowCancel})
			check(err)
			if action != od.EditCancel || field != "old" {
				panic("cancel")
			}
			if value(d.EditText("", od.TextEditor{Capacity: 128})) != "Yo" {
				panic("multiline")
			}
		}
		if scenario == "events" {
			event, ok, err := d.ReadEventTimeout(time.Second)
			check(err)
			if !ok || event.Source != od.RemoteInput || event.Key.Rune != '🔑' || value(d.ReadKey()).Code != od.KeyUp {
				panic("events")
			}
			b := []byte{1}
			if value(d.ReadRaw(b, time.Second)) != 1 || b[0] != 0 {
				panic("raw NUL")
			}
		}
		if scenario == "legacy" && value(d.SetUnsolicitedOutput(true)) {
			panic("suppression lost")
		}
		if scenario == "notify" {
			if value(d.Connection()) != od.Connected {
				panic("stdio carrier")
			}
			fmt.Fprintf(os.Stderr, "@answer %c\n", value(d.Answer("PQ")))
			od.NotifyHangup()
		}
		if scenario == "idle" || scenario == "expired" {
			if !value(d.SetUnsolicitedOutput(false)) {
				panic("suppression")
			}
			if scenario == "idle" {
				check(d.SetInactivity(od.Inactivity{Timeout: time.Second}))
				check(d.ResetInactivity())
			} else {
				check(d.SetTimeRemaining(0))
			}
			if _, err := d.ReadKey(); !errors.Is(err, od.ErrSessionEnded) {
				panic(fmt.Sprintf("read after expiry: %v", err))
			}
		} else if scenario == "lost" || scenario == "notify" {
			for {
				if err := d.Poll(); err != nil {
					if !errors.Is(err, od.ErrSessionEnded) {
						return err
					}
					break
				}
			}
			if !errors.Is(d.SetSilent(false), od.ErrSessionEnded) {
				panic("live after shutdown")
			}
		} else {
			if scenario == "lines" {
				fmt.Fprintf(os.Stderr, "@lines %s|%s|%s\n", value(d.ReadLine(3)),
					value(d.ReadLine(3)), value(d.ReadLine(3)))
			}
			if scenario == "lf" {
				fmt.Fprintf(os.Stderr, "@lf %s\n", value(d.ReadLine(3)))
			}
			fmt.Fprintf(os.Stderr, "@answer %c\n", value(d.Answer("PQ")))
			if scenario == "telnet" {
				info, ok, err := d.TelnetBinary()
				check(err)
				if !ok || info.Mode != od.BinaryReceive || !info.Reported {
					panic("STATUS")
				}
			}
			if scenario == "registry" {
				check(d.WithReservation("Players", 0, func() error { return nil }))
			}
			if scenario == "gap" {
				check(d.SetTimeRemaining(15 * time.Minute))
			}
		}
		return nil
	}))
	x, ok := od.LastExitInfo()
	if !ok {
		panic("no snapshot")
	}
	fmt.Fprintf(os.Stderr, "@exit %d|%d|%d|%d|%d%d\n", x.Reason, x.ErrorLevel,
		bit(x.Hangup), x.MinutesRemaining, bit(x.ANSI), bit(x.RIP))
}
