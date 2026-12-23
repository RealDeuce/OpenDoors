package opendoors_test

import (
	"bytes"
	"encoding/binary"
	"errors"
	"io"
	"net"
	"testing"
	"time"

	od "github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

func receive(t *testing.T, peer net.Conn, want []byte) {
	t.Helper()
	data := make([]byte, len(want))
	_, err := io.ReadFull(peer, data)
	if err != nil || !bytes.Equal(data, want) {
		t.Fatalf("received %x, want %x: %v", data[:min(24, len(data))], want[:min(24, len(want))], err)
	}
}

func TestTransport(t *testing.T) {
	for _, scenario := range []string{"local", "raw", "none", "rx", "tx", "both"} {
		t.Run(scenario, func(t *testing.T) {
			bbsdev := scenario == "raw"
			isolated(t, "TestTransport", scenario, bbsdev, func(t *testing.T) {
				cfg := od.Config{Local: true, Silent: true}
				var peer net.Conn
				if scenario != "local" {
					cfg, peer = remote(t, !bbsdev, "UTF-8", true)
				}
				cfg.TelnetBinary = map[string]od.TelnetBinary{"none": od.BinaryNone, "rx": od.BinaryReceive, "tx": od.BinaryTransmit, "both": od.BinaryBoth}[scenario]
				t.Setenv("OPENDOORS_TELNET_BINARY", "BOTH")
				must(t, cfg.Run(func(d *od.Door) error {
					return d.WithUnsolicitedOutputDisabled(func() error {
						if scenario == "local" || scenario == "raw" {
							if _, ok, err := d.TelnetBinary(); ok || err != nil {
								t.Fatal(ok, err)
							}
						}
						switch scenario {
						case "local":
							if n, err := d.ReadRaw([]byte{1}, 0); n != 0 || !errors.Is(err, od.ErrNoRemote) {
								t.Fatal(n, err)
							}
							if n, err := d.WriteRaw([]byte{1}, 0); n != 0 || !errors.Is(err, od.ErrNoRemote) {
								t.Fatal(n, err)
							}
						case "raw":
							testRaw(t, d, peer)
						default:
							testTelnet(t, d, peer, cfg.TelnetBinary)
						}
						return nil
					})
				}))
			})
		})
	}
}

func testRaw(t *testing.T, d *od.Door, peer net.Conn) {
	buf := make([]byte, 16)
	if n, err := d.ReadRaw(nil, od.WaitForever); n != 0 || err != nil {
		t.Fatal(n, err)
	}
	if n, err := d.ReadRaw(buf, 0); n != 0 || !errors.Is(err, od.ErrTimeout) {
		t.Fatal(n, err)
	}
	for _, op := range []func([]byte, time.Duration) (int, error){d.ReadRaw, d.WriteRaw} {
		if n, err := op(buf, -2); n != 0 || !errors.Is(err, od.ErrInvalidParameter) {
			t.Fatal(n, err)
		}
	}
	send(t, peer, "\x00\xff\x1b[A")
	n, err := d.ReadRaw(buf, time.Second)
	if err != nil || n == 0 || n > 5 {
		t.Fatal(n, err)
	}
	stream := d.RawStream()
	must(t, stream.SetDeadline(time.Now().Add(2*time.Second)))
	_, err = io.ReadFull(stream, buf[n:5])
	must(t, err)
	if string(buf[:5]) != "\x00\xff\x1b[A" {
		t.Fatal(buf)
	}
	send(t, peer, "\xc3")
	if _, ok, err := d.ReadEventTimeout(15 * time.Millisecond); ok || err != nil {
		t.Fatal(ok, err)
	}
	if n, err := d.ReadRaw(buf, 0); n != 1 || buf[0] != 0xc3 || err != nil {
		t.Fatal(n, buf, err)
	}
	send(t, peer, "\xc3XY")
	if _, err := d.ReadEvent(); !errors.Is(err, od.ErrEncoding) {
		t.Fatal(err)
	}
	if _, err := d.ReadRaw(buf, 0); !errors.Is(err, od.ErrUnsupported) {
		t.Fatal(err)
	}
	if k, err := d.ReadKey(); err != nil || k.Rune != 'X' {
		t.Fatal(k, err)
	}
	if _, err := io.ReadFull(stream, buf[:1]); err != nil || buf[0] != 'Y' {
		t.Fatal(buf, err)
	}
	send(t, peer, "\x00\x03abc")
	var length uint16
	must(t, binary.Read(stream, binary.BigEndian, &length))
	if length != 3 {
		t.Fatal(length)
	}
	_, err = io.ReadFull(stream, buf[:length])
	must(t, err)
	must(t, binary.Write(stream, binary.BigEndian, length))
	if n, err := stream.Write(buf[:length]); n != 3 || err != nil {
		t.Fatal(n, err)
	}
	receive(t, peer, []byte("\x00\x03abc"))
	must(t, stream.SetDeadline(time.Now().Add(-time.Second)))
	for name, set := range map[string]func(time.Time) error{
		"both": stream.SetDeadline, "read": stream.SetReadDeadline, "write": stream.SetWriteDeadline,
	} {
		if err := set(time.Now().Add(90 * 24 * time.Hour)); !errors.Is(err, od.ErrInvalidParameter) {
			t.Errorf("%s deadline outside native range: %v", name, err)
		}
	}
	// A rejected update must leave both expired deadlines in place.
	if _, err := stream.Read(buf); !errors.Is(err, od.ErrTimeout) {
		t.Fatal(err)
	}
	if _, err := stream.Write(buf); !errors.Is(err, od.ErrTimeout) {
		t.Fatal(err)
	}
	must(t, stream.SetDeadline(time.Time{}))
	send(t, peer, "!")
	if n, err := stream.Read(buf); n != 1 || buf[0] != '!' || err != nil {
		t.Fatal(n, err)
	}
}

func testTelnet(t *testing.T, d *od.Door, peer net.Conn, mode od.TelnetBinary) {
	check := func(want od.TelnetBinary, reported bool) {
		v, ok, err := d.TelnetBinary()
		if err != nil || !ok || v.Mode != want || v.Reported != reported {
			t.Fatal(v, ok, err)
		}
	}
	check(mode, false)
	receive(t, peer, []byte{255, 253, 5})
	if n, err := d.WriteRaw([]byte{13, 255}, time.Second); n != 2 || err != nil {
		t.Fatal(n, err)
	}
	if mode == od.BinaryTransmit || mode == od.BinaryBoth {
		receive(t, peer, []byte{13, 255, 255})
	} else {
		receive(t, peer, []byte{13, 0, 255, 255})
	}
	// IAC doubling exceeds V6's 4096-byte frame on the first attempt.
	data := bytes.Repeat([]byte{255}, 4096)
	n, err := d.WriteRaw(data, 0)
	if n <= 0 || n >= len(data) || !errors.Is(err, od.ErrTimeout) {
		t.Fatal(n, err)
	}
	if m, err := d.WriteRaw(data[n:], time.Second); m+n != len(data) || err != nil {
		t.Fatal(m, err)
	}
	receive(t, peer, bytes.Repeat([]byte{255}, 8192))
	send(t, peer, "\r\x00\xff\xff")
	one := make([]byte, 1)
	read := func(want byte) {
		n, err := d.ReadRaw(one, time.Second)
		if n != 1 || err != nil || one[0] != want {
			t.Fatal(n, err, one)
		}
	}
	read(13)
	if mode == od.BinaryReceive || mode == od.BinaryBoth {
		read(0)
	}
	read(255)
	send(t, peer, "\xff\xfb\x05")
	if _, err := d.ReadRaw(one, 50*time.Millisecond); !errors.Is(err, od.ErrTimeout) {
		t.Fatal(err)
	}
	receive(t, peer, []byte{255, 250, 5, 1, 255, 240, 255, 254, 5})
	send(t, peer, string([]byte{255, 250, 5, 0, 251, 0, 255, 240, 255, 252, 5, 13, 0}))
	read(13)
	read(0)
	check(od.BinaryReceive, true)
}
