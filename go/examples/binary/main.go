// Binary echoes one ODBIN1 frame to a dedicated remote protocol client.
package main

import (
	"encoding/binary"
	"errors"
	"flag"
	"fmt"
	"log"
	"time"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

func main() {
	cfg := opendoors.ConfigEx{Config: opendoors.Config{Program: "Binary", Version: "1.0"}}
	cfg.RegisterFlags(flag.CommandLine)
	flag.Parse()
	err := cfg.Run(func(d *opendoors.Door) error {
		return d.WithUnsolicitedOutputDisabled(func() error { return exchange(d) })
	})
	if err != nil {
		log.Fatal(err)
	}
}

func requireBinary(d *opendoors.Door) error {
	status, telnet, err := d.TelnetBinary()
	if err != nil {
		return err
	}
	if telnet && status.Mode != opendoors.BinaryBoth {
		return errors.New("requires bidirectional Telnet BINARY")
	}
	return nil
}

func exchange(d *opendoors.Door) error {
	end := time.Now().Add(10 * time.Second)
	send := func(data []byte) error {
		for len(data) > 0 {
			if err := requireBinary(d); err != nil {
				return err
			}
			left := time.Until(end)
			if left <= 0 {
				return opendoors.ErrTimeout
			}
			n, err := d.WriteRaw(data, min(250*time.Millisecond, left))
			data = data[n:]
			if err != nil && !errors.Is(err, opendoors.ErrTimeout) {
				return err
			}
		}
		return nil
	}
	if err := send([]byte("ODBIN1")); err != nil {
		return err
	}
	stream := d.RawStream()
	if err := stream.SetReadDeadline(end); err != nil {
		return err
	}
	var frame [4098]byte
	size := 2
	for received := 0; received < size; {
		n, err := stream.Read(frame[received:size])
		if err != nil {
			return err
		}
		// Input processing may have replaced the inherited BINARY setting.
		if err := requireBinary(d); err != nil {
			return err
		}
		received += n
		if received == 2 {
			size = 2 + int(binary.BigEndian.Uint16(frame[:2]))
			if size > len(frame) {
				return fmt.Errorf("frame length %d exceeds 4096", size-2)
			}
		}
	}
	if err := d.ResetInactivity(); err != nil {
		return err
	}
	return send(frame[:size])
}
