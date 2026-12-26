package opendoors_test

import (
	"errors"
	"fmt"
	"io"
	"net"
	"os"
	"testing"
	"text/template"
	"time"

	od "github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

// Supply a real connection in a disposable child process. Keep the door
// endpoint alive until the native owner returns it. Only the peer uses Go I/O.
func remote(t *testing.T, telnet bool, encoding string, ansi bool) (od.Config, net.Conn) {
	t.Helper()
	listener, err := net.Listen("tcp4", "127.0.0.1:0")
	if err != nil {
		t.Fatal(err)
	}
	defer listener.Close()
	conn, err := net.DialTimeout("tcp4", listener.Addr().String(), 3*time.Second)
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { conn.Close() })
	peer, err := listener.Accept()
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { peer.Close() })
	if err := peer.SetDeadline(time.Now().Add(10 * time.Second)); err != nil {
		t.Fatal(err)
	}
	raw, err := conn.(*net.TCPConn).SyscallConn()
	if err != nil {
		t.Fatal(err)
	}
	var handle uintptr
	if err := raw.Control(func(fd uintptr) { handle = fd }); err != nil {
		t.Fatal(err)
	}
	cfg := od.Config{Silent: true}
	if telnet {
		cfg.DropFile = "door32.sys"
		text := fmt.Sprintf("2\n%d\n38400\nBBS\n17\nFixture Caller\nFixture Alias\n42\n60\n1\n3\n", handle)
		if err := os.WriteFile(cfg.DropFile, []byte(text), 0600); err != nil {
			t.Fatal(err)
		}
	} else {
		graphics := "N"
		if ansi {
			graphics = "Y"
		}
		text := fmt.Sprintf("1.0\nsocket\n%d\nFixture Caller\n42\n80\n25\n%s\nN\n1.332\n\n%s\nen-US\nBBS 1.0\nFixture\nOperator\n42\n7\nN\n", handle, graphics, encoding)
		if err := os.WriteFile("BBSDEV.DRP", []byte(text), 0600); err != nil {
			t.Fatal(err)
		}
	}
	return cfg, peer
}

func must(t *testing.T, err error) {
	t.Helper()
	if err != nil {
		t.Fatal(err)
	}
}

func TestOutput(t *testing.T) {
	for _, scenario := range []string{"local", "utf8", "cp437", "plain", "file"} {
		t.Run(scenario, func(t *testing.T) {
			bbsdev := scenario != "local"
			isolated(t, "TestOutput", scenario, bbsdev, func(t *testing.T) {
				if !bbsdev {
					cfg := od.Config{Local: true, Silent: true}
					must(t, cfg.Run(func(d *od.Door) error { testScreen(t, d); return nil }))
					return
				}
				encoding := "IBM437"
				if scenario == "utf8" {
					encoding = "UTF-8"
				}
				cfg, peer := remote(t, false, encoding, scenario != "plain")
				cfg.EncodingErrors = od.Replace
				must(t, cfg.Run(func(d *od.Door) error {
					if c, err := d.Connection(); err != nil || c != od.Connected {
						t.Fatal(c, err)
					}
					var want string
					switch scenario {
					case "plain", "file":
						if scenario == "plain" && !errors.Is(d.SetAttribute(4), od.ErrNoANSI) {
							t.Fatal("ANSI accepted")
						}
						must(t, os.WriteFile("greet.ans", []byte("graphics"), 0600))
						must(t, os.WriteFile("greet.asc", []byte("plain"), 0600))
						if d.SendFile("missing") == nil || d.SendFile("greet\x00") == nil {
							t.Fatal("invalid file")
						}
						must(t, d.SendFile("greet"))
						want = "graphics"
						if scenario == "plain" {
							want = "plain"
						}
					default:
						must(t, d.WriteEmulated([]byte("private"), od.OutputLocal))
						must(t, d.Printf("%s%%\n", "é─☃"))
						out := d.TextWriter()
						for _, p := range []string{"abc\r", "\nx\ry\n", "\xc3", "\xa9"} {
							if n, err := out.Write([]byte(p)); err != nil || n != len(p) {
								t.Fatal(n, err)
							}
						}
						must(t, template.Must(template.New("example").Parse("{{.}}")).Execute(out, "!"))
						must(t, out.Flush())
						must(t, d.WriteEncoded([]byte("R\x00T"), od.OutputRemote))
						want = "\x82\xc4?%\r\nabc\r\nx\ry\r\n\x82!R\x00T"
						if scenario == "utf8" {
							want = "é─?%\r\nabc\r\nx\ry\r\né!R\x00T"
						}
					}
					buf := make([]byte, len(want))
					if _, err := io.ReadFull(peer, buf); err != nil || string(buf) != want {
						t.Fatalf("got %q, want %q (%v)", buf, want, err)
					}
					return nil
				}))
			})
		})
	}
}

func testScreen(t *testing.T, d *od.Door) {
	graphics, err := d.SupportsColor()
	must(t, err)
	cursorKeys, err := d.SupportsCursor()
	must(t, err)
	if !graphics || !cursorKeys {
		t.Fatal("local graphics")
	}
	must(t, d.PrintBatch(nil))
	must(t, d.FinishPage(&od.Pager{Rows: 1, Lines: 1}))
	if n, err := d.PageChunk(&od.Pager{Rows: 1, Lines: 1}, []byte("held")); err != nil || n != 0 {
		t.Fatal(n, err)
	}
	must(t, d.PrintLiteral("%", od.Yellow, od.Blue))
	if !errors.Is(d.PrintLiteral("", 16, 0), od.ErrInvalidParameter) {
		t.Fatal("invalid foreground")
	}
	cell := func(row, col int) od.Cell {
		v, err := d.Cell(row, col)
		must(t, err)
		return v
	}
	cursor := func(y, x int) {
		r, c, err := d.Cursor()
		if err != nil || r != y || c != x {
			t.Fatalf("cursor %d,%d want %d,%d (%v)", r, c, y, x, err)
		}
	}
	must(t, d.ClearScreen())
	must(t, d.SetColor(od.Yellow, od.Blue))
	must(t, d.Printf("%d%% \x60red\x60", 42))
	cursor(0, 9)
	if c := cell(0, 2); c.Rune != '%' || c.Attribute != 0x1e {
		t.Fatal(c)
	}
	must(t, d.SetAttribute(7))
	if moved, err := d.TrySetCursor(300, 0); err != nil || moved {
		t.Fatalf("outside window: %v, %v", moved, err)
	}
	cursor(0, 9)
	if moved, err := d.TrySetCursor(1, 0); err != nil || !moved {
		t.Fatalf("inside window: %v, %v", moved, err)
	}
	must(t, d.Println("é┌─┐"))
	cursor(2, 0)
	if cell(1, 2).Rune != '─' {
		t.Fatal("encoding")
	}
	if !errors.Is(d.Print("prefix☃"), od.ErrEncoding) {
		t.Fatal("strict conversion")
	}
	w := d.TextWriter()
	if n, err := w.Write([]byte("bad☃")); n != 0 || !errors.Is(err, od.ErrEncoding) {
		t.Fatal(n, err)
	}
	if n, err := w.Write([]byte{0xc3}); n != 1 || err != nil {
		t.Fatal(n, err)
	}
	if !errors.Is(w.Flush(), od.ErrEncoding) {
		t.Fatal("lost UTF-8 prefix")
	}
	if d.SetCursor(-1, 2) == nil || d.SetCursor(65535, 0) == nil || d.SetColor(16, 0) == nil || d.DrawBox(od.Rect{Left: 1, Right: 256, Bottom: 2}) == nil || d.Scroll(od.Rect{Top: 1}, 1) == nil {
		t.Fatal("invalid drawing accepted")
	}
	if _, err := d.Cell(0, 65535); err == nil {
		t.Fatal("invalid cell")
	}
	if !errors.Is(d.WriteEncoded([]byte("x"), od.OutputRemote), od.ErrNoRemote) || !errors.Is(d.WriteEncoded(nil, od.OutputLocal), od.ErrUnsupported) || d.WriteEmulated(nil, od.OutputRemote) == nil || d.WriteEmulated([]byte{0}, od.OutputBoth) == nil {
		t.Fatal("invalid destination or NUL")
	}
	cursor(2, 0)
	must(t, d.WriteEmulated([]byte("\x1b[3;1Hxyz"), od.OutputBoth))
	if cell(2, 0).Rune != 'x' {
		t.Fatal("emulation")
	}
	must(t, d.SetCursor(2, 1))
	must(t, d.ClearLine())
	if cell(2, 1).Rune != ' ' {
		t.Fatal("clear line")
	}
	must(t, d.Scroll(od.Rect{Right: 4, Bottom: 2}, 1))
	if cell(0, 0).Rune != 'é' {
		t.Fatal("scroll")
	}
	must(t, d.DrawBox(od.Rect{Left: 1, Top: 4, Right: 9, Bottom: 9}))
	if cell(4, 1).Rune == ' ' {
		t.Fatal("box")
	}
	saved, err := d.SaveScreen()
	must(t, err)
	must(t, d.ClearScreen())
	if cell(0, 0).Rune != ' ' || d.RestoreScreen(nil) == nil {
		t.Fatal("clear or empty restore")
	}
	must(t, d.RestoreScreen(saved))
	if cell(0, 0).Rune != 'é' {
		t.Fatal("restore")
	}
}
