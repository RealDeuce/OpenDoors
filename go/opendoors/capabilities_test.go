package opendoors_test

import (
	"errors"
	"image"
	"image/color"
	"os"
	"runtime"
	"slices"
	"testing"
	"time"

	od "github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

func TestInvalidChoices(t *testing.T) {
	var d od.Door
	for _, choices := range []string{"", "\n", "\n\n", "a\x00b"} {
		if _, err := d.Choose(choices); !errors.Is(err, od.ErrInvalidParameter) {
			t.Fatalf("Choose(%q) returned %v", choices, err)
		}
	}
}

func TestCapabilities(t *testing.T) {
	for _, name := range []string{"screen", "session", "edit", "editUTF8", "files", "settings", "process", "bitmap", "queue"} {
		t.Run(name, func(t *testing.T) {
			remoteCase := name == "edit" || name == "editUTF8" || name == "files"
			isolated(t, "TestCapabilities", name, remoteCase, func(t *testing.T) {
				cfg := od.Config{Local: true, Silent: true}
				var setup od.Setup
				var keys func(string)
				if remoteCase {
					charset := "IBM437"
					if name == "editUTF8" {
						charset = "UTF-8"
					}
					c, peer := remote(t, false, charset, true)
					cfg = c
					keys = func(s string) { send(t, peer, s) }
				}
				var exiting, parsed, configRead bool
				if name == "settings" {
					must(t, os.WriteFile("test.cfg", []byte("EXTRA hello\n"), 0600))
					setup = od.Setup{Arguments: []string{"-EXTRA", "world"}, ConfigFile: "test.cfg", Port: new(uint8(0)), EightBit: new(true), BeforeInit: func(s *od.Settings) error {
						s.Colors.MenuTitle = 42
						s.Colors.MenuText = 73
						s.Caller.Uploads = 17
						return nil
					}, Hooks: od.Hooks{Argument: func(_ *od.HookContext, key, value string) { parsed = value == "world" }, ConfigLine: func(_ *od.HookContext, key, value string) {
						if key == "EXTRA" {
							configRead = true
						}
					}, BeforeExit: func(*od.HookContext) { exiting = true }}}
				}
				if name == "queue" {
					cfg.Registry = "tickets"
				}
				must(t, cfg.RunWith(setup, func(d *od.Door) error {
					switch name {
					case "screen":
						size, err := d.ScreenSnapshotSize()
						must(t, err)
						if size <= 0 {
							t.Fatal(size)
						}
						saved, err := d.SaveLocalScreen()
						must(t, err)
						must(t, d.RestoreLocalScreen(saved))
						r := od.Rect{Right: 1, Bottom: 1}
						block := []od.Cell{{'é', 12}, {' ', 1}, {'─', 5}, {'X', 10}}
						must(t, d.WriteCells(r, block))
						if !errors.Is(d.WriteCells(r, block[:3]), od.ErrInvalidParameter) {
							t.Fatal("short block")
						}
						if _, err := d.ReadCells(od.Rect{Right: 65535, Bottom: 65535}); err == nil {
							t.Fatal("oversize rectangle")
						}
						marker := errors.New("aborted")
						err = d.WithWindow(od.Rect{Right: 12, Bottom: 4}, od.WindowStyle{Title: "Test", Border: 13}, func() error {
							c, err := d.Cell(0, 0)
							must(t, err)
							if c.Attribute != 13 {
								t.Fatal(c)
							}
							return marker
						})
						if !errors.Is(err, marker) {
							t.Fatal(err)
						}
						got, err := d.ReadCells(r)
						must(t, err)
						if !slices.Equal(got, block) {
							t.Fatal(got)
						}
						must(t, d.ScrollWithoutClear(r, 1))
						c, err := d.Cell(0, 0)
						must(t, err)
						if c != block[2] {
							t.Fatal(c)
						}
						attr, err := d.ParseAttribute("bright yellow on blue")
						must(t, err)
						if attr != 0x1e {
							t.Fatal(attr)
						}
						must(t, d.SetCursor(6, 0))
						must(t, d.PrintMarkup("100%"))
						must(t, d.Repeat('é', 270))
					case "session":
						if _, err := d.DetectTerminal(); err != nil {
							t.Fatal(err)
						}
						must(t, d.OpenLog("late.log"))
						must(t, d.Log("late"))
						prev, err := d.SetUnsolicitedOutput(false)
						must(t, err)
						if !prev {
							t.Fatal("default unsolicited")
						}
						_, err = d.SetUnsolicitedOutput(true)
						must(t, err)
						_, _, err = d.ReadInputUntil(od.RawInput, 0)
						must(t, err)
						_, _, err = d.PollByte()
						must(t, err)
						if _, err := d.Choose(""); !errors.Is(err, od.ErrInvalidParameter) {
							t.Fatal(err)
						}
						if _, _, err := d.HotkeyMenu("missing", "A\r", true); err != nil {
							t.Fatal(err)
						}

						if !errors.Is(d.SetDTR(false), od.ErrNoRemote) {
							t.Fatal("local DTR")
						}
						if err := d.SetStatusLine(9); !errors.Is(err, od.ErrInvalidParameter) {
							t.Fatal(err)
						}
						if _, ok, err := d.ReadInput(od.TranslateControls, 0); ok || err != nil {
							t.Fatal(ok, err)
						}
						if err := d.StartProgram(od.Program{}); !errors.Is(err, od.ErrInvalidParameter) {
							t.Fatal(err)
						}
						if err := d.RunCommand(""); !errors.Is(err, od.ErrInvalidParameter) {
							t.Fatal(err)
						}
						must(t, d.SetEightBit(true))
						b, err := d.EightBit()
						must(t, err)
						if !b {
							t.Fatal("eight-bit state lost")
						}
						_, err = d.LocalDisplayIsTTY()
						must(t, err)
						start, err := d.Elapsed()
						must(t, err)
						_, ok, err := d.ReadEventUntil(start)
						must(t, err)
						if ok {
							t.Fatal("unexpected event")
						}
						if !errors.Is(d.SetPersonality("unknown"), od.ErrUnsupported) && runtime.GOOS != "windows" {
							t.Fatal("personality")
						}
					case "files":
						keys("q\r\ny")
						value, err := d.ReadKeyByte()
						must(t, err)
						if value != 'q' {
							t.Fatal(value)
						}
						answer, err := d.Choose("\r")
						must(t, err)
						if answer != '\r' {
							t.Fatal(answer)
						}
						answer, err = d.Choose("\nYN\r")
						must(t, err)
						if answer != 'Y' {
							t.Fatal(answer)
						}

						must(t, os.WriteFile("file.ans", []byte("@#ABC\r\nhello\r\n@#END\r\nx"), 0600))
						must(t, d.SendFileSection("file", "ABC"))
						must(t, os.WriteFile("FILES.BBS", []byte(" Sample list\r\n"), 0600))
						must(t, d.ListFiles("FILES.BBS"))
						if d.SendFileSection("file", "missing") == nil || d.ListFiles("bad\x00") == nil {
							t.Fatal("bad file accepted")
						}
						if _, ok, err := d.ShowMenu("file", "A\r"); ok || err != nil {
							t.Fatal(ok, err)
						}
					case "editUTF8":
						keys("αé\réα\x1a")
						value, _, err := d.EditField(od.Field{Format: "U", Row: 2, Options: od.CP437Field})
						must(t, err)
						if value != "É" {
							t.Fatal(value)
						}
						text, err := d.EditTextCP437("", od.TextEditor{})
						must(t, err)
						if text != "éα" {
							t.Fatal(text)
						}
					case "edit":
						keys("b")
						choice, err := d.Popup(od.PopupMenu{Items: []string{"^Alpha", "^Beta"}, Keep: true})
						must(t, err)
						if choice != 1 {
							t.Fatal(choice)
						}
						must(t, d.ClosePopup(0))
						keys("12\r")
						value, action, err := d.EditField(od.Field{Format: "##", Row: 2})
						must(t, err)
						if action != od.EditAccept || value != "12" {
							t.Fatal(value, action)
						}
						keys("\xe0\x82\r")
						value, _, err = d.EditField(od.Field{Format: "U", Row: 2, Options: od.CP437Field})
						must(t, err)
						if value != "É" {
							t.Fatal(value)
						}
						keys("a!\r")
						value, _, err = d.EditField(od.Field{Format: "U#", Row: 2, Options: od.Unrestricted})
						must(t, err)
						if value != "a!" {
							t.Fatal(value)
						}
						keys("\x82\xe0\x1a")
						high, err := d.EditTextCP437("", od.TextEditor{})
						must(t, err)
						if high != "éα" {
							t.Fatal(high)
						}
						keys("a2z1\r")
						value, err = d.ReadLineRange(8, '0', '9')
						must(t, err)
						if value != "21" {
							t.Fatal(value)
						}
						keys("Yo\x1a")
						called := false
						text, err := d.EditText("", od.TextEditor{Capacity: 128, OnMenu: func(*od.EditorMenu) (bool, error) { called = true; return true, nil }})
						must(t, err)
						if !called || text != "Yo" {
							t.Fatal(text, called)
						}
					case "settings":
						snap, err := d.Settings()
						must(t, err)
						if snap.Colors.MenuTitle != 42 || snap.Colors.MenuText != 73 || snap.Caller.Uploads != 17 {
							t.Fatal(snap.Colors.MenuTitle, snap.Prompts.PressKey, snap.Caller.Uploads)
						}
						must(t, d.UpdateSettings(func(s *od.Settings) error {
							s.Prompts.PressKey = "Prêss"
							s.Caller.Alias = "Tést"
							s.Caller.Uploads++
							return nil
						}))
						user, err := d.User()
						must(t, err)
						if user.Alias != "Tést" {
							t.Fatal(user)
						}
						if err := d.UpdateSettings(func(s *od.Settings) error { s.Caller.Uploads = 99; s.Caller.Alias = "bad\x00"; return nil }); !errors.Is(err, od.ErrInvalidParameter) {
							t.Fatal(err)
						}
						after, err := d.Settings()
						must(t, err)
						if after.Prompts.PressKey != "Prêss" || after.Caller.Uploads != 18 || snap.Caller.Uploads != 17 {
							t.Fatal("partial update")
						}
					case "process":
						defer func() { must(t, d.Finish(7, false)) }()

						args, err := od.SplitCommandLine("one two")
						must(t, err)
						if !slices.Equal(args, []string{"one", "two"}) {
							t.Fatal(args)
						}
						if runtime.GOOS != "windows" {
							status, err := d.RunProgram(od.Program{Path: "/bin/sh", Args: []string{"-c", "exit $RESULT"}, Env: []string{"RESULT=7"}})
							must(t, err)
							must(t, d.RunCommand("exit 0"))
							must(t, d.StartProgram(od.Program{Path: "/usr/bin/true"}))
							if status != 7 {
								t.Fatal(status)
							}
						}
					case "bitmap":
						mode := od.BitmapMode{Size: image.Pt(3, 2), Colors: 2}
						err := d.WithBitmap(mode, func(b *od.Bitmap) error {
							frame := image.NewPaletted(image.Rect(0, 0, 3, 2), color.Palette{color.Black, color.White})
							must(t, b.Present(frame))
							must(t, b.SetPointerVisible(false))
							_, _, err := b.Wait(0)
							return err
						})
						if err != nil && !errors.Is(err, od.ErrUnsupported) {
							t.Fatal(err)
						}
						if !errors.Is(d.WithBitmap(od.BitmapMode{}, func(*od.Bitmap) error { return nil }), od.ErrInvalidParameter) {
							t.Fatal("invalid mode")
						}
					case "queue":
						ticket, err := d.RequestReservation("files")
						must(t, err)
						now, err := d.Elapsed()
						must(t, err)
						ok, err := ticket.WaitUntil(now + time.Second)
						must(t, err)
						if !ok {
							t.Fatal("timeout")
						}
						must(t, ticket.Close())
						if _, err = ticket.Wait(0); err == nil {
							t.Fatal("expired ticket")
						}
					}
					return nil
				}))
				if name == "settings" && (!exiting || !parsed || !configRead) {
					t.Fatal("callbacks", exiting, parsed, configRead)
				}
			})
		})
	}
}

func TestSetup(t *testing.T) {
	for _, bad := range []od.Setup{
		{DefaultPersonality: od.Standard, DefaultDraw: func(*od.Console, od.PersonalityOperation) {}},
		{Arguments: []string{"bad\x00"}}, {ConfigFile: "bad\x00"},
		{HotKeys: []od.HotKey{{Key: 0}}}, {Personalities: []od.Personality{{Name: "two"}}},
	} {
		if err := bad.Validate(); !errors.Is(err, od.ErrInvalidParameter) {
			t.Fatal(err)
		}
	}
	t.Run("hooks", func(t *testing.T) {
		isolated(t, "TestSetup", "hooks", false, func(t *testing.T) {
			var polled, started, stopped bool
			cfg := od.Config{Silent: true, Local: true, Notifications: true}
			setup := od.Setup{
				HotKeys: []od.HotKey{{Key: 0x3210, Run: func(*od.HookContext) {}}},
				Hooks:   od.Hooks{Kernel: func(*od.HookContext) { polled = true }, BeforeChat: func(*od.HookContext) bool { started = true; return false }, AfterChat: func(*od.HookContext) { stopped = true }},
			}
			must(t, cfg.RunWith(setup, func(d *od.Door) error {
				must(t, d.Poll())
				must(t, d.Chat())
				if !polled || !started {
					t.Fatal(polled, started, stopped)
				}
				settings, err := d.Settings()
				must(t, err)
				if settings.Keys.HotKeyCount != 1 || settings.Keys.HotKeys[0] != 0x3210 {
					t.Fatal(settings.Keys)
				}
				if err := d.UpdateSettings(func(s *od.Settings) error { s.Prompts.TimeWarning = "%s"; return nil }); !errors.Is(err, od.ErrInvalidParameter) {
					t.Fatal(err)
				}
				return nil
			}))
		})
	})
}

var requireConsole bool

func TestPersonality(t *testing.T) {
	var c od.Console
	if _, err := c.ReadCells(od.Rect{}); !errors.Is(err, od.ErrSessionEnded) {
		t.Fatal(err)
	}
	for _, err := range []error{c.WriteCells(od.Rect{}, []od.Cell{{Rune: 'A'}}), c.SetCursor(1, 1), c.SetAttribute(7), c.Printf("%s", "test"), c.AddKey(1), c.RemoveKey(1), c.RequestUpdate(), c.SetStatusText("hello")} {
		if !errors.Is(err, od.ErrSessionEnded) {
			t.Fatal(err)
		}
	}
	if _, err := c.StatusText(); !errors.Is(err, od.ErrSessionEnded) {
		t.Fatal(err)
	}
	if _, err := c.Age(); !errors.Is(err, od.ErrSessionEnded) {
		t.Fatal(err)
	}
	gui := "foo"
	if err := (od.Setup{GUICommandLine: &gui, Arguments: []string{"-N", "1"}}).Validate(); !errors.Is(err, od.ErrInvalidParameter) {
		t.Fatal(err)
	}
	if _, err := c.Bounds(); !errors.Is(err, od.ErrSessionEnded) {
		t.Fatal(err)
	}
	var called bool
	var drawErr error
	p := od.Personality{Name: "Example", Bottom: 21, Draw: func(c *od.Console, op od.PersonalityOperation) {
		if op != od.InitializePersonality {
			return
		}
		called = true
		drawErr = testConsole(c)
	}}
	cfg := od.Config{Local: true, Silent: true}
	setup := od.Setup{Personalities: []od.Personality{p}}
	must(t, setup.Validate())
	must(t, cfg.Validate())
	t.Run("register", func(t *testing.T) {
		isolated(t, "TestPersonality", "register", false, func(t *testing.T) {
			err := cfg.RunWith(setup, func(d *od.Door) error {
				if e := d.SetPersonality("Example"); e != nil {
					return e
				}
				if !called {
					t.Fatal("no initialization callback")
				}
				return drawErr
			})
			if err != nil && !errors.Is(err, od.ErrUnsupported) {
				t.Fatal(err)
			}
			if requireConsole && err != nil {
				t.Fatal(err)
			}
			if runtime.GOOS != "windows" && !errors.Is(err, od.ErrUnsupported) {
				t.Fatal("unexpected console support")
			}
		})
	})
}

func testConsole(c *od.Console) error {
	if _, err := c.Settings(); err != nil {
		return err
	}
	if err := c.UpdateSettings(func(s *od.Settings) error { s.Colors.ChatCaller = 1; return nil }); err != nil {
		return err
	}
	bounds, err := c.Bounds()
	if err != nil {
		return err
	}
	if bounds.Right < 1 || bounds.Bottom < 1 {
		return errors.New("empty console")
	}
	if err = c.SetCursor(0, 0); err != nil {
		return err
	}
	if err = c.SetAttribute(7); err != nil {
		return err
	}
	if err = c.Printf("status %d", 1); err != nil {
		return err
	}
	cells, err := c.ReadCells(od.Rect{})
	if err != nil {
		return err
	}
	if cells[0].Rune != 's' {
		return errors.New("lost console cell")
	}
	if err = c.WriteCells(od.Rect{}, cells); err != nil {
		return err
	}
	if err = c.SetStatusText("Café"); err != nil {
		return err
	}
	if text, err := c.StatusText(); err != nil || text != "Café" {
		return errors.New("status text")
	}
	if _, err = c.Age(); err != nil {
		return err
	}
	if err = c.AddKey(0x1234); err != nil {
		return err
	}
	if err = c.RemoveKey(0x1234); err != nil {
		return err
	}
	return c.RequestUpdate()
}

func TestEditorMenu(t *testing.T) {
	t.Run("popup", func(t *testing.T) {
		isolated(t, "TestEditorMenu", "popup", true, func(t *testing.T) {
			cfg, peer := remote(t, false, "IBM437", true)
			must(t, cfg.Run(func(d *od.Door) error {
				var expired *od.EditorMenu
				send(t, peer, "go\x1as")
				text, err := d.EditText("", od.TextEditor{Capacity: 1, Grow: true, OnMenu: func(menu *od.EditorMenu) (bool, error) {
					expired = menu
					index, err := menu.Popup(od.PopupMenu{Items: []string{"^Save", "^Continue"}})
					return index == 0, err
				}})
				if text != "go" || err != nil {
					t.Fatal(text, err)
				}
				if _, err := expired.Popup(od.PopupMenu{}); !errors.Is(err, od.ErrSessionEnded) {
					t.Fatal(err)
				}
				return nil
			}))
		})
	})
}
