package opendoors_test

import (
	"errors"
	"io"
	"math"
	"net"
	"testing"
	"time"

	od "github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

func send(t *testing.T, peer net.Conn, data string) {
	t.Helper()
	if n, err := io.WriteString(peer, data); err != nil || n != len(data) {
		t.Fatal(n, err)
	}
}

func awaitKey(t *testing.T, d *od.Door) {
	t.Helper()
	deadline := time.Now().Add(time.Second)
	for {
		ready, err := d.KeyPending()
		must(t, err)
		if ready {
			return
		}
		if time.Now().After(deadline) {
			t.Fatal("no key queued")
		}
		time.Sleep(time.Millisecond)
	}
}

func TestInput(t *testing.T) {
	for _, scenario := range []string{"local", "keys", "lines", "timed", "strict", "replace", "lost", "manual_lost", "idle"} {
		t.Run(scenario, func(t *testing.T) {
			bbsdev := scenario != "local"
			isolated(t, "TestInput", scenario, bbsdev, func(t *testing.T) {
				cfg := od.Config{Local: true, Silent: true}
				var peer net.Conn
				if bbsdev {
					encoding := "UTF-8"
					if scenario == "keys" {
						encoding = "IBM437"
					}
					cfg, peer = remote(t, false, encoding, true)
				}
				if scenario == "replace" {
					cfg.EncodingErrors = od.Replace
				}
				if scenario == "idle" {
					cfg.Inactivity = &od.Inactivity{Timeout: time.Second}
				}
				var setup od.Setup
				if scenario == "manual_lost" {
					setup.BeforeInit = func(s *od.Settings) error {
						s.Options.Disabled |= od.DisableCarrierDetection
						return nil
					}
				}
				must(t, cfg.RunWith(setup, func(d *od.Door) error {
					switch scenario {
					case "local":
						if _, ok, err := d.PollInput(); ok || err != nil {
							t.Fatal(ok, err)
						}
						if _, ok, err := d.PollEvent(); ok || err != nil {
							t.Fatal(ok, err)
						}
						must(t, d.Sleep(0))
						must(t, d.Sleep(100*time.Nanosecond))
						must(t, d.ResetInactivity())
						if !errors.Is(d.Sleep(-1), od.ErrInvalidParameter) {
							t.Fatal("negative sleep")
						}
					case "keys":
						send(t, peer, "Z\x82\x1b[A\x1b[24~\x05\x00\x4b")
						awaitKey(t, d)
						ev, ok, err := d.PollEvent()
						if err != nil || !ok || ev.Source != od.RemoteInput || ev.Key.Rune != 'Z' {
							t.Fatal(ev, ok, err)
						}
						for _, want := range []od.Key{{Rune: 'é'}, {Code: od.KeyUp}, {Code: od.KeyF12}, {Rune: 5}, {Code: od.KeyLeft}} {
							if k, err := d.ReadKey(); k != want || err != nil {
								t.Fatal(k, want, err)
							}
						}
						send(t, peer, "D")
						awaitKey(t, d)
						must(t, d.ClearInput())
						if _, ok, err := d.PollEvent(); ok || err != nil {
							t.Fatal(ok, err)
						}
						send(t, peer, "ab\b cde\rxy")
						for _, n := range []int{0, 65535} {
							if _, err := d.ReadLine(n); !errors.Is(err, od.ErrInvalidParameter) {
								t.Fatal(n, err)
							}
						}
						if line, err := d.ReadLine(3); line != "a c" || err != nil {
							t.Fatal(line, err)
						}
						for _, choices := range []string{"", "\r", "é"} {
							if _, err := d.Answer(choices); !errors.Is(err, od.ErrInvalidParameter) {
								t.Fatal(choices, err)
							}
						}
						if c, err := d.Answer("YN"); c != 'Y' || err != nil {
							t.Fatal(c, err)
						}
						send(t, peer, "a\r\nb\r\nc\r\nd\r\nxq")
						o := od.ReadOptions{}
						if a, err := d.ReadLine(1); a != "a" || err != nil {
							t.Fatal(a, err)
						}
						if b, err := d.ReadLineWith(1, o); b != "b" || err != nil {
							t.Fatal(b, err)
						}
						if c, err := d.ReadCP437(1, o); string(c) != "c" || err != nil {
							t.Fatal(c, err)
						}
						if d1, err := d.ReadLine(1); d1 != "d" || err != nil {
							t.Fatal(d1, err)
						}
						if x, err := d.ReadChar(o); x != 'x' || err != nil {
							t.Fatal(x, err)
						}
						if q, err := d.AnswerWith("PQ", 0, o); q != 'Q' || err != nil {
							t.Fatal(q, err)
						}
						// DEL becomes extended Delete before the prompt sees it.
						send(t, peer, "\x08\x7f\x1b[A\x01Z")
						for _, want := range []rune{'\b', 1, 'Z'} {
							if got, err := d.ReadChar(od.ReadOptions{Controls: true}); err != nil || got != want {
								t.Fatal(got, want, err)
							}
						}
						send(t, peer, "0200\r\n\r\nx2")
						if _, err := d.ReadInt(5, 20, od.IntOptions{InvalidAttribute: new(byte(14))}); !errors.Is(err, od.ErrInvalidInput) {
							t.Fatal(err)
						}
						zero := int32(0)
						if n, err := d.ReadInt(0, 20, od.IntOptions{Default: &zero}); n != 0 || err != nil {
							t.Fatal(n, err)
						}
						if k, err := d.Pause("", od.PauseOptions{}); k != 'x' || err != nil {
							t.Fatal(k, err)
						}
						if i, err := d.Select([]string{"a", "b"}, 2, od.ReadOptions{}); i != 1 || err != nil {
							t.Fatal(i, err)
						}
					case "lines":
						line := func(want string) {
							t.Helper()
							if got, err := d.ReadLine(20); got != want || err != nil {
								t.Fatalf("got %q, want %q (%v)", got, want, err)
							}
						}
						send(t, peer, "one\r\ntwo\r\n\r\nthree\nfour\r\rfive\r")
						for _, want := range []string{"one", "two", "", "three", "four", "", "five"} {
							line(want)
						}
						// A CR must complete a line even before its LF arrives.
						if _, ok, err := d.PollEvent(); ok || err != nil {
							t.Fatal(ok, err)
						}
						send(t, peer, "\nX\r\n")
						for _, want := range "X\r\n" {
							if k, err := d.ReadKey(); k.Rune != want || err != nil {
								t.Fatal(k, want, err)
							}
						}
						// Switching to binary input must leave every byte intact.
						send(t, peer, "raw\r\n\nZ")
						line("raw")
						var buf [1]byte
						if n, err := d.ReadRaw(buf[:], time.Second); n != 1 || buf[0] != '\n' || err != nil {
							t.Fatal(n, buf, err)
						}
						if k, err := d.ReadKey(); k.Rune != '\n' || err != nil {
							t.Fatal(k, err)
						}
					case "timed":
						for _, duration := range []time.Duration{-1, math.MaxUint32 * time.Millisecond, math.MaxInt64} {
							if _, _, err := d.ReadEventTimeout(duration); !errors.Is(err, od.ErrInvalidParameter) {
								t.Fatal(duration, err)
							}
						}
						for _, delay := range []time.Duration{0, 1, 20 * time.Millisecond} {
							start := time.Now()
							if _, ok, err := d.ReadEventTimeout(delay); ok || err != nil || time.Since(start) > time.Second {
								t.Fatal(delay, ok, err)
							}
						}
						send(t, peer, "\x1b")
						awaitKey(t, d)
						start := time.Now()
						if e, ok, err := d.ReadEventTimeout(20 * time.Millisecond); !ok || err != nil || e.Key.Rune != 27 || time.Since(start) > 200*time.Millisecond {
							t.Fatal(e, ok, err, time.Since(start))
						}
						send(t, peer, "M")
						if e, ok, err := d.ReadEventTimeout((math.MaxUint32 - 1) * time.Millisecond); !ok || err != nil || e.Key.Rune != 'M' {
							t.Fatal(e, ok, err)
						}
					case "strict", "replace":
						for _, b := range []byte{0xf0, 0x9f, 0x94} {
							send(t, peer, string([]byte{b}))
							if _, ok, err := d.ReadEventTimeout(15 * time.Millisecond); ok || err != nil {
								t.Fatal(ok, err)
							}
						}
						send(t, peer, "\x91\xc3X\xffA")
						if ev, err := d.ReadEvent(); ev.Key.Rune != '🔑' || err != nil {
							t.Fatal(ev, err)
						}
						for _, want := range "XA" {
							k, err := d.ReadKey()
							if scenario == "strict" && !errors.Is(err, od.ErrEncoding) || scenario == "replace" && (err != nil || k.Rune != '�') {
								t.Fatal(k, err)
							}
							if k, err = d.ReadKey(); k.Rune != want || err != nil {
								t.Fatal(k, err)
							}
						}
						send(t, peer, "\xc3")
						if _, ok, err := d.ReadEventTimeout(20 * time.Millisecond); ok || err != nil {
							t.Fatal(ok, err)
						}
						if b, ok, err := d.ReadInput(od.RawInput, 0); !ok || b.Byte != 0xc3 || err != nil {
							t.Fatal(b, ok, err)
						}
						send(t, peer, "\xa9\xff🔑é\x05\x05é�")
						for _, tc := range []struct {
							mode     od.InputMode
							value    byte
							extended bool
						}{
							{od.CP437Input, 0x82, false},
							{od.CP437PreserveControls, 5, false},
							{od.CP437Input, 0x48, true},
							{od.PreserveControls, 0xc3, false},
							{od.TranslateControls, 0xa9, false},
						} {
							b, ok, err := d.ReadInput(tc.mode, time.Second)
							if err != nil || !ok || b.Byte != tc.value || b.Extended != tc.extended || b.Source != od.RemoteInput {
								t.Fatal(tc, b, ok, err)
							}
						}
						if k, err := d.ReadKey(); k.Rune != '�' || err != nil {
							t.Fatal(k, err)
						}
						send(t, peer, "\xf0\x9f\x94")
						if _, ok, err := d.ReadInput(od.CP437Input, 30*time.Millisecond); ok || err != nil {
							t.Fatal(ok, err)
						}
						if _, ok, err := d.ReadInputUntil(od.RawInput, 0); ok || err != nil {
							t.Fatal(ok, err)
						}
						if in, ok, err := d.ReadInput(od.RawInput, 0); !ok || in.Byte != 0xf0 || err != nil {
							t.Fatal(in, ok, err)
						}
						send(t, peer, "\x91Z")
						end, err := d.Elapsed()
						must(t, err)
						if in, ok, err := d.ReadInputUntil(od.CP437Input, end+time.Second); !ok || in.Byte != 'Z' || err != nil {
							t.Fatal(in, ok, err)
						}
						send(t, peer, "AéZ\r")
						if line, err := d.ReadLine(3); line != "Aé" || err != nil {
							t.Fatal(line, err)
						}
						send(t, peer, "☃\r")
						line, err := d.ReadLine(3)
						if scenario == "strict" && (line != "" || !errors.Is(err, od.ErrEncoding)) ||
							scenario == "replace" && (line != "☃" || err != nil) {
							t.Fatal(line, err)
						}
					case "lost", "manual_lost":
						must(t, peer.Close())
						_, _, err := d.ReadEventTimeout(time.Second)
						exit, ended := d.ExitInfo()
						if scenario == "manual_lost" {
							if !errors.Is(err, od.ErrDisconnected) || ended {
								t.Fatal(err, exit, ended)
							}
						} else if !errors.Is(err, od.ErrSessionEnded) || !ended || exit.Reason != od.ReasonCarrierLost {
							t.Fatal(err, exit, ended)
						}
					case "idle":
						if _, _, err := d.ReadEventTimeout(5 * time.Second); !errors.Is(err, od.ErrSessionEnded) {
							t.Fatal(err)
						}
						if !errors.Is(d.Poll(), od.ErrSessionEnded) {
							t.Fatal("re-entered after exit")
						}
					}
					return nil
				}))
			})
		})
	}
}
