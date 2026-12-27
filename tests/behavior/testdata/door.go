// A separate program so the audit uses only the exported Go API.
package main

import (
	"errors"
	"flag"
	"fmt"
	"image"
	"image/color"
	"os"
	"slices"
	"strconv"
	"strings"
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
	if scenario == "handle" {
		fd := value(strconv.Atoi(os.Args[len(os.Args)-1]))
		if !od.IsStreamSocket(uintptr(fd)) || od.IsStreamSocket(2) {
			panic("handle type")
		}
	}
	if scenario == "editor" {
		t := value(od.OpenLocalTerminal())
		w, h, e := t.Size()
		if e != nil || w != 80 || h != 24 {
			panic("size")
		}
		frame := value(od.NewCanvas(1, 1))
		defer frame.Close()
		check(frame.Put(0, 0, od.Glyph{'♔', 1, 14, 213, 4}))
		if !value(t.CanvasCapabilities(frame, od.CanvasMode{Indexed: true})).Indexed {
			panic("editor palette")
		}
		check(t.Present(frame, od.CanvasMode{UTF8: true, Indexed: true}, 4, 2))
		read := func() od.Key {
			for {
				k, ready, e := t.Poll()
				check(e)
				if ready {
					return k
				}
			}
		}
		if read().Code != od.KeyUp || read().Rune != 'é' {
			panic("key")
		}
		check(t.Close())
		check(value(od.OpenLocalTerminal()).Close())
		if _, err := os.Stdin.Read(make([]byte, 1)); err != nil {
			panic(err)
		}
		check((od.Config{Local: true, Silent: true}).Run(func(*od.Door) error { return nil }))
		return
	}
	var held, other *od.FileLock
	if scenario == "lost" {
		check(value(od.LockFile("Ω.lck", od.SharedLock, 0, od.NativeLock)).Close())
		if ticket, ok, err := od.TryLockFile("game.lck", od.ExclusiveLock, od.PortableLock); ticket != nil || ok || err != nil {
			panic("exclusive contention")
		}
		check(value(od.LockFile("game.lck", od.SharedLock, 0, od.PortableLock)).Close())
		if _, err := od.LockFile("game.lck", od.ExclusiveLock, 25*time.Millisecond, od.PortableLock); !errors.Is(err, od.ErrTimeout) {
			panic(err)
		}
		held = value(od.LockFile("player.lck", od.ExclusiveLock, 0, od.PortableLock))
		other = value(od.LockFile("scores.lck", od.ExclusiveLock, 0, od.PortableLock))
	}
	var cfg od.ConfigEx
	if scenario == "application" {
		flag.Bool("maintain", false, "maintain scores")
	}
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
	if scenario == "identity" || scenario == "bbsdev" || scenario == "doordrop" {
		path := os.Args[3]
		if _, err := od.DetectDropFile(path, od.DropDORINFO); err == nil {
			panic("accepted wrong format")
		}
		var r *od.DropRecord
		if scenario == "identity" {
			if _, err := od.DetectDropFile(".", od.DropNone); err == nil || !strings.Contains(err.Error(), "ambiguous") {
				panic("ambiguity")
			}
			blank := value(od.DropOptions{AllowBlankAccount: true}.Read("blank.dat", od.DropDoor32))
			if blank.ID() != "" || blank.Number() != "" || blank.Endpoint() != "é" || value(blank.Source()).Endpoint != "é" {
				panic("missing account")
			}
			var issue *od.DropError
			if _, err := od.FindDropFile(".", od.DropBBSDev, od.DropDoor32); !errors.As(err, &issue) || issue.Kind != od.DropInvalid {
				panic("preferred record")
			}
			r = value(od.FindDropFile(".", od.DropDORINFO, od.DropDoor32, od.DropBBSDev))
			if !strings.HasSuffix(r.Path(), "door32.sys") {
				panic("selected path")
			}
		} else {
			format := od.DropBBSDev
			if scenario == "doordrop" {
				format = od.DropDoorDrop
			}
			r = value(od.ReadDropFile("caller.data", format))
			check(os.Remove("caller.data"))
		}
		if r.Node() != "7" {
			panic("wrong original node")
		}
		switch scenario {
		case "identity":
			if r.Format() != od.DropDoor32 || r.Encoding() != od.CP437 || r.Name() != "RealDeuce" || r.Alias() != "MixedCASE" || r.Number() != "65553" || r.Connection() != "telnet" {
				panic("DOOR32")
			}
		case "bbsdev":
			if r.Name() != "Caller with original UTF-8 spelling beyond 36 bytes 🔑" || r.ID() != "🔑:7" || r.Encoding() != od.UTF8 {
				panic("BBSDEV")
			}
		case "doordrop":
			if r.ID() != "ID-7" {
				panic("DOORDROP")
			}
		}
		check(os.Remove(path))
		originalName := r.Name()
		r.NameBytes()[0] = 0
		saved := value(r.Source())
		if saved.Name != originalName || *saved.Security != "42" || !*saved.ANSI {
			panic("source")
		}
		switch scenario {
		case "identity":
			handle, hasHandle := r.Handle()
			baud, hasBaud := r.BaudRate()
			if r.Transport() != od.TransportTelnet || !hasHandle || handle != 0 || !hasBaud || baud != 38400 {
				panic("transport")
			}
			if *saved.Baud != "38400" || saved.LocalDisplay != nil {
				panic("source rate")
			}
		case "bbsdev":
			if *saved.LocalDisplay || saved.Baud != nil || *saved.Rows != "25" {
				panic("source display")
			}
		default:
			if *saved.Seconds != "115" || saved.Rows != nil {
				panic("source time")
			}
		}
		cfg.Record = r
	}
	if scenario == "dorinfo" || scenario == "gap" {
		format, node, name := od.DropDORINFO, "10", "CaLLeR"
		if scenario == "gap" {
			format, node, name = od.DropGAP, "7", "Caller"
		}
		r := value(od.DetectDropFile(os.Args[3], format))
		if r.Node() != node || r.Name() != name {
			panic("legacy source")
		}
		if scenario == "dorinfo" {
			check(os.Remove(r.Path()))
		}
		cfg.Record = r
	}
	var setup od.Setup
	var chatEvents string
	if scenario == "chat" {
		setup.Hooks.BeforeChat = func(*od.HookContext) bool { chatEvents += "start"; return false }
		setup.Hooks.AfterChat = func(*od.HookContext) { chatEvents += "end" }
	}
	policy := os.Getenv("OD_TEST_POLICY")
	setup.BeforeInit = func(s *od.Settings) error {
		switch policy {
		case "primary":
			s.Options.Disabled |= od.DisableWildcat
		case "readonly", "readonly-lost", "readonly-limit":
			s.Options.Disabled |= od.DisableWriteback | od.DisableRIPClear
		case "local-eof":
			s.Options.Disabled |= od.DisableRemoteStdio | od.DisableWriteback | od.EOFDisconnect
		case "local-stream":
			s.Options.Disabled |= od.DisableRemoteStdio | od.DisableWriteback
		}
		return nil
	}
	if scenario == "stdio" && policy == "" {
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
			ticket := value(d.RequestReservation("Players"))
			if value(ticket.WaitUntil(0)) {
				panic("contended ticket")
			}
			check(ticket.Close())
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
			if od.FitText("Rene\u0301e李", 6, '?') != "Renée?" || od.FitText("Rene\u0301e", 5, 0) != "Renée" {
				panic("accent")
			}
			if od.FitText(" \033R\000enée\177🔑! ", 5, 0) != "Renée" || u.DisplayName() != "Mixedcase" || !t.Fits(80, 23) || t.Fits(80, 24) {
				panic("text")
			}
			info := value(d.LaunchInfo())
			if info.Format != od.DropDoor32 || info.Local || info.HasSourceKey || info.SourceNumber != "65553" || info.SourceID != info.SourceNumber {
				panic("launch")
			}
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
			local, remote, err := d.ScreenGeneration()
			check(err)
			if _, _, ok, err := d.PhysicalSize(); ok || err != nil {
				panic("redirected")
			}
			check(d.Poll())
			if l, r, err := d.ScreenGeneration(); l != local || r != remote || err != nil {
				panic("poll invalidated")
			}
			fmt.Fprintf(os.Stderr, "@key %s\n", u.ID.Bytes())
			if value(d.WriteRaw([]byte("雪"), time.Second)) != 3 {
				panic("short write")
			}
			if l, r, err := d.ScreenGeneration(); l != local || r == remote || err != nil {
				panic("raw generation")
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
		if scenario == "services" {
			check(d.OpenLog("session.log"))
			check(d.Log("Vote recorded 100%"))
			check(d.RunCommand("printf audit > child.txt; exit 3"))
			program := od.Program{Path: "/bin/sh", Args: []string{"-c", "exit $RESULT"}, Env: []string{"RESULT=7"}}
			if value(d.RunProgram(program)) != 7 {
				panic("child status")
			}
		}
		if scenario == "menu" {
			check(d.SendFile("banner"))
			check(d.SendFileSection("parts.asc", "TWO"))
			check(d.ListFiles("FILES.BBS"))
		}
		if scenario == "operator" {
			mode := od.BitmapMode{Size: image.Pt(32, 24), Colors: 2}
			for _, err := range []error{d.WithBitmap(mode, func(*od.Bitmap) error { return nil }), d.SetPersonality("STANDARD"), d.SetStatusLine(0)} {
				if !errors.Is(err, od.ErrUnsupported) {
					panic(fmt.Sprintf("operator: %v", err))
				}
			}
		}
		if scenario == "bitmap" {
			check(d.SetSilent(false))
		}
		if scenario == "geometry" || scenario == "identity" {
			g := value(d.Geometry())
			rows, columns, source := 25, 80, od.SizeAssumed
			if scenario == "geometry" {
				rows, columns, source = 23, 100, od.SizeSupplied
			}
			if g.Rows != rows || g.Columns != columns || g.PageLength != 23 || g.RowSource != source || g.ColumnSource != source || g.PageSource != source {
				panic("size")
			}
		}
		check(d.Print("Renée `%> "))
		if strings.HasPrefix(scenario, "page-") {
			data := []byte("A\r\nB\nC\r\nD\rE\n\fF\r")
			for i := 0; i <= len(data); i++ {
				var p od.Pager
				for _, chunk := range [][]byte{data[:i], nil, data[i:]} {
					if value(d.PageChunk(&p, chunk)) != len(chunk) {
						panic("unexpected pause")
					}
				}
				check(d.FinishPage(&p))
				check(d.FinishPage(&p))
			}
		}
		if scenario == "pager" {
			page := od.Pager{Rows: 2, Lines: 1}
			rest := value(os.ReadFile("ref.txt"))
			if value(d.PageChunk(&page, []byte("A\r"))) != 2 {
				panic("header")
			}
			for len(rest) > 0 {
				n := value(d.PageChunk(&page, rest))
				if n == 0 {
					k := value(d.Pause("More?", od.PauseOptions{}))
					if k == 'q' {
						break
					}
					if k == '=' {
						page.Rows = 0
					}
					page.Lines = 0
				}
				rest = rest[n:]
			}
			if len(rest) > 0 || page.Rows != 0 {
				panic("nonstop")
			}
			page = od.Pager{Rows: 1}
			if value(d.PageChunk(&page, []byte("E\nskip"))) != 2 || value(d.Pause("End?", od.PauseOptions{})) != 'q' {
				panic("abort")
			}
		}
		if scenario == "on-demand" {
			p := od.ChoicePage{First: 65536, Total: 65539, Size: 2, LabelAttribute: 4, PromptAttribute: 2, Previous: "< ", Next: "> ", Quit: "Q"}
			check(d.SetAttribute(7))
			for {
				items := []string{"C"}
				if p.First == 65536 {
					items = []string{"A", "B"}
				}
				index, selected, err := d.SelectPage(items, p, od.ReadOptions{})
				check(err)
				p.First = index
				if selected {
					break
				}
			}
			if _, _, err := d.SelectPage([]string{"C"}, p, od.ReadOptions{}); p.First != 65538 || err != od.ErrCancelled {
				panic("page")
			}
		}
		if scenario == "choices" {
			items := []string{"One", "Two", "Three"}
			o := od.ReadOptions{}
			if value(d.Pause("Any?", od.PauseOptions{})) != 0 || value(d.Pause("Enter?", od.PauseOptions{EnterOnly: true})) != 13 {
				panic("pause")
			}
			if value(d.Select(items, 2, o)) != 2 {
				panic("index")
			}
			if _, err := d.Select(items[:1], 1, o); err != od.ErrCancelled {
				panic("cancel")
			}
		}
		if scenario == "frame" {
			for !value(d.KeyPending()) {
				check(d.Sleep(time.Millisecond))
			}
			if _, ok, err := d.PollInput(); err != nil || ok {
				panic("partial")
			}
			check(d.Print("!"))
			for i := 0; i < 10; i++ {
				check(d.Sleep(10 * time.Millisecond))
				check(d.Poll())
			}
			e, ok, err := d.PollInput()
			check(err)
			if !ok || e.Event.Key.Code != od.KeyUp || e.Arrival+30*time.Millisecond > value(d.Elapsed()) {
				panic("arrival")
			}
			e, ok, err = d.PollInput()
			check(err)
			if !ok || e.Event.Key.Rune != '🔑' {
				panic("Unicode")
			}
			for i := 0; i < 30; i++ {
				check(d.Sleep(10 * time.Millisecond))
				check(d.Poll())
			}
			check(d.Print("?"))
			for i := 0; i < 10; i++ {
				check(d.Sleep(10 * time.Millisecond))
				check(d.Poll())
			}
			for _, c := range "\x1b[A" {
				e, ok, err = d.PollInput()
				check(err)
				if !ok || e.Event.Key.Rune != c {
					panic("late continuation")
				}
			}
			if _, _, err := d.PollInput(); !errors.Is(err, od.ErrEncoding) {
				panic("interrupted character")
			}
			e, ok, err = d.PollInput()
			check(err)
			if !ok || e.Event.Key.Rune != 'X' || e.Arrival < 250*time.Millisecond {
				panic("replay timestamp")
			}
		}
		if scenario == "canvas" {
			c := value(od.NewCanvas(3, 1))
			defer c.Close()
			mode := od.CanvasMode{UTF8: true, Indexed: true, Wide: true}
			caps := value(d.CanvasCapabilities(c, od.OutputRemote, mode))
			if !caps.Unicode || !caps.Wide || !caps.Indexed || caps.BMPOnly {
				panic("canvas capabilities")
			}
			check(c.Put(0, 0, od.Glyph{'é', 1, 14, 213, 4}))
			check(c.Put(1, 0, od.Glyph{'丁', 2, 14, 213, 4}))
			check(d.Present(c, od.OutputRemote, mode, 0, 0))
			check(d.Present(c, od.OutputRemote, mode, 0, 0))
			check(d.Present(c, od.OutputRemote, mode, 40, 12))
			check(d.Present(c, od.OutputRemote, mode, 40, 12))
			check(d.Present(c, od.OutputRemote, mode, 98, 39))
			check(d.Present(c, od.OutputRemote, mode, 65535, 65535))
			check(d.Present(c, od.OutputRemote, mode, 0, 0))
			check(c.Put(1, 0, od.Glyph{'X', 1, 14, 213, 4}))
			check(d.Present(c, od.OutputRemote, mode, 0, 0))
			check(c.Put(0, 0, od.Glyph{160, 1, 14, 213, 4}))
			check(d.Present(c, od.OutputRemote, od.CanvasMode{}, 0, 0))
			check(c.Invalidate(od.OutputLocal))
			check(d.Present(c, od.OutputRemote, od.CanvasMode{}, 0, 0))
			check(c.Invalidate(od.OutputRemote))
			check(d.Present(c, od.OutputRemote, od.CanvasMode{}, 0, 0))
			check(d.Print("!"))
			check(d.Present(c, od.OutputRemote, od.CanvasMode{}, 0, 0))
		}
		if scenario == "batch" || scenario == "batch-plain" {
			if value(d.SupportsColor()) {
				check(d.SetAttribute(7))
			}
			check(d.Print("|"))
			runs := []od.LiteralRun{{Text: "A", Attribute: 4}, {Text: "%", Attribute: 4}, {Text: "B", Attribute: 2}}
			for _, r := range runs {
				check(d.PrintLiteral(r.Text, od.Color(r.Attribute), od.Black))
			}
			check(d.Print("!|"))
			check(d.PrintBatch(runs))
			check(d.Print("!"))
		}
		if scenario == "literal" || scenario == "fallback" {
			graphics := scenario == "literal"
			hasColor, err := d.SupportsColor()
			check(err)
			cursor, err := d.SupportsCursor()
			check(err)
			if hasColor != graphics || cursor != graphics {
				panic("graphics")
			}
			if graphics {
				check(d.SetAttribute(14))
			}
			check(d.PrintLiteral("\x60red\x60%é", od.Red, od.Black))
			attr := byte(4)
			if value(d.Pause("Go?", od.PauseOptions{Inline: true, Attribute: &attr})) != 'x' {
				panic("pause")
			}
			check(d.Print("!"))
		}
		if scenario == "integer" {
			retry, defaultPrice := "!", int32(11)
			if value(d.ReadInt(5, 20, od.IntOptions{Invalid: &retry, InvalidAttribute: new(byte(14))})) != 18 {
				panic("retry")
			}
			if value(d.ReadInt(5, 20, od.IntOptions{Default: &defaultPrice})) != 11 {
				panic("default")
			}
			if value(d.ReadInt(-1<<31, 0, od.IntOptions{})) != -1<<31 {
				panic("range")
			}
		}
		if strings.HasSuffix(scenario, "-warning") {
			text := "[warn]"
			check(d.SetDoorMessages(&text, nil))
			check(d.SetDoorTimeLimit(10*time.Second, 9*time.Second))
			opts := od.ReadOptions{Discard: true, Echo: scenario != "silent-warning"}
			if scenario == "mask-warning" {
				opts.Mask = '*'
			}
			if string(value(d.ReadCP437(2, opts))) != "aX" {
				panic("lost answer")
			}
			for _, key := range []rune{8, 5} {
				if value(d.ReadChar(od.ReadOptions{Controls: true})) != key {
					panic("control")
				}
			}
		}
		if scenario == "prompt" {
			var zero time.Duration
			if _, err := d.ReadLineWith(8, od.ReadOptions{Deadline: &zero}); !errors.Is(err, od.ErrTimeout) {
				panic(err)
			}
			if value(d.ReadLineWith(8, od.ReadOptions{})) != "pasS" {
				panic("hidden")
			}
			check(d.Print("|"))
			if string(value(d.ReadCP437(8, od.ReadOptions{Echo: true, Mask: '*'}))) != "\x82" {
				panic("mask")
			}
			if value(d.ReadLineWith(4, od.ReadOptions{})) != "🔑" {
				panic("unicode")
			}
			if value(d.AnswerWith("PQ", 'P', od.ReadOptions{Echo: true, Newline: true})) != 'P' {
				panic("default")
			}
			if value(d.ReadChar(od.ReadOptions{})) != '🔑' ||
				value(d.ReadChar(od.ReadOptions{CP437Only: true, Echo: true})) != 'é' ||
				value(d.ReadChar(od.ReadOptions{CP437Only: true, Controls: true})) != 8 {
				panic("CP437 character filtering")
			}
			if value(d.ReadChar(od.ReadOptions{})) != 'a' || value(d.AnswerWith("PQ", 0, od.ReadOptions{})) != 'Q' {
				panic("choice")
			}
			for _, key := range []rune{3, '\r', '🔑'} {
				if _, err := d.ReadLineWith(8, od.ReadOptions{Cancel: key}); !errors.Is(err, od.ErrCancelled) {
					panic(err)
				}
			}
		}
		if scenario == "bitmap" {
			mode := od.BitmapMode{Size: image.Pt(32, 24), Colors: 2}
			check(d.WithBitmap(mode, func(b *od.Bitmap) error {
				frame := image.NewPaletted(image.Rect(0, 0, 32, 24), color.Palette{color.Black, color.White})
				frame.Pix[0] = 1
				check(b.Present(frame))
				check(b.SetPointerVisible(false))
				check(b.SetPointerVisible(true))
				_, _, err := b.Wait(0)
				return err
			}))
		}
		if scenario == "chat" {
			check(d.UpdateSettings(func(s *od.Settings) error { s.Options.Paging = od.PageDisabled; return nil }))
			if value(d.CanPage()) {
				panic("disabled")
			}
			check(d.UpdateSettings(func(s *od.Settings) error {
				s.Options.Paging = od.PageDuringHours
				s.Options.PageEndMinute = s.Options.PageStartMinute
				return nil
			}))
			if !value(d.CanPage()) {
				panic("all day")
			}
			check(d.PageSysop())
			check(d.Chat())
			if chatEvents != "startend" || value(d.Settings()).State.ChatActive {
				panic("chat hooks")
			}
		}
		if scenario == "menu" {
			choice, selected, err := d.HotkeyMenu("menu.asc", "Q", true)
			check(err)
			if !selected || choice != 'Q' {
				panic("hotkey")
			}
			if value(d.Popup(od.PopupMenu{Items: []string{"^Alpha", "^Beta"}})) != 1 {
				panic("popup")
			}
		}
		if scenario == "screen" {
			check(d.ClearScreen())
			local := value(d.SaveLocalScreen())
			check(d.RestoreLocalScreen(local))
			if value(d.TrySetCursor(40, 0)) || !value(d.TrySetCursor(1, 0)) {
				panic("cursor placement")
			}
			check(d.Print("AB"))
			row, col, err := d.Cursor()
			check(err)
			if row != 1 || col != 2 {
				panic("cursor")
			}
			cells := value(d.ReadCells(od.Rect{Top: 1, Bottom: 1, Right: 1}))
			check(d.Scroll(od.Rect{Right: 4, Bottom: 3}, 1))
			if value(d.Cell(0, 0)).Rune != 'A' {
				panic("scroll")
			}
			check(d.WithWindow(od.Rect{Right: 15, Bottom: 6}, od.WindowStyle{Title: "Box", Border: 13}, func() error {
				if value(d.Cell(0, 0)).Rune == 'A' {
					panic("no window")
				}
				return nil
			}))
			if value(d.Cell(0, 0)).Rune != 'A' {
				panic("window restore")
			}
			check(d.DrawBox(od.Rect{Left: 1, Top: 4, Right: 9, Bottom: 9}))
			area := od.Rect{Left: 90, Top: 30, Right: 91, Bottom: 30}
			check(d.WriteCells(area, cells))
			if value(d.ScreenSnapshotSize()) <= 4004 {
				panic("screen size")
			}
			screen := value(d.SaveScreen())
			check(d.SetCursor(30, 90))
			check(d.ClearLine())
			if value(d.Cell(30, 90)).Rune != ' ' {
				panic("clear line")
			}
			check(d.RestoreScreen(screen))
			if !slices.Equal(value(d.ReadCells(area)), cells) {
				panic("restore screen")
			}
		}
		if scenario == "render" {
			cp := od.EncodeCP437("é雪", '?')
			if string(cp) != "\x82?" || value(od.CP437.Decode(cp)) != "é?" {
				panic("CP437")
			}
			if value(d.ParseAttribute("bright red on blue")) != 0x1c {
				panic("color")
			}
			check(d.ClearScreen())
			check(d.PrintMarkup("`bright red on blue`100%"))
			check(d.Repeat('é', 2))
			check(d.WriteEncoded([]byte("X"), od.OutputBoth))
			if c := value(d.Cell(0, 3)); c.Rune != '%' || c.Attribute != 0x1c || value(d.Cell(0, 4)).Rune != 'é' || value(d.Cell(0, 6)).Rune != 'X' {
				panic("markup")
			}
			for _, fragment := range []string{"\x1b[3;", "2", "HYZ"} {
				check(d.WriteEmulated([]byte(fragment), od.OutputBoth))
			}
			if value(d.Cell(2, 1)).Rune != 'Y' || value(d.Cell(2, 2)).Rune != 'Z' {
				panic("emulation")
			}
		}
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
		if scenario == "deadline" {
			done := "Done!"
			check(d.SetDoorMessages(nil, &done))
			if !errors.Is(d.SetDoorDeadline(0, 0), od.ErrSessionEnded) {
				panic("deadline zero")
			}
		} else if scenario == "limit" || scenario == "hostcut" {
			limit, balance := 10*time.Second, time.Minute
			if scenario == "limit" {
				limit, balance = 2*time.Second, 20*time.Minute
			}
			check(d.SetDoorTimeLimit(10*time.Second, 0))
			check(d.ClearDoorDeadline())
			if policy != "" {
				warning, expiry := "5% left", "Out!"
				check(d.SetDoorMessages(&warning, &expiry))
				check(d.SetDoorDeadline(value(d.Elapsed())+limit, time.Second))
			} else {
				check(d.SetDoorTimeLimit(limit, time.Second))
			}
			budget, err := d.TimeBudget()
			check(err)
			if budget.SampledAt > value(d.Elapsed()) {
				panic("future sample")
			}
			if scenario == "limit" && (budget.Source != od.TimeDoor || budget.Remaining != limit) ||
				scenario == "hostcut" && (budget.Source != od.TimeHost || budget.Remaining != time.Second) {
				panic("wrong limiting factor")
			}
			if value(d.TimeRemaining()).Duration != balance {
				panic("cap charged")
			}
			if scenario == "limit" {
				check(d.SetTimeRemaining(15 * time.Minute))
			}
			if !errors.Is(d.PageSysop(), od.ErrSessionEnded) {
				panic("paging outlived deadline")
			}
		} else if scenario == "idle" || scenario == "expired" {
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
		} else if scenario == "poll-close" {
			want := []rune{'x', '\x1b'}
			for {
				input, ok, err := d.PollInput()
				if errors.Is(err, od.ErrSessionEnded) {
					break
				}
				check(err)
				if ok {
					if len(want) == 0 || input.Event.Key.Rune != want[0] {
						panic("unexpected final key")
					}
					want = want[1:]
				}
			}
			if len(want) != 0 {
				panic("missing final key")
			}
		} else if scenario == "lost" || scenario == "notify" || policy == "local-eof" {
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
	if held != nil {
		if _, err := od.LockFile("player.lck", od.SharedLock, 0, od.PortableLock); !errors.Is(err, od.ErrTimeout) {
			panic(err)
		}
		check(value(od.LockFile("game.lck", od.ExclusiveLock, 250*time.Millisecond, od.PortableLock)).Close())
		check(held.Close())
		check(other.Close())
	}
	if info, ok := od.LastWritebackInfo(); !ok || info.Code != 0 {
		panic("writeback")
	}
	x, ok := od.LastExitInfo()
	if !ok {
		panic("no snapshot")
	}
	fmt.Fprintf(os.Stderr, "@exit %d|%d|%d|%d|%d%d\n", x.Reason, x.ErrorLevel,
		bit(x.Hangup), x.MinutesRemaining, bit(x.ANSI), bit(x.RIP))
}
