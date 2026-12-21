// Ski advances a narrowing course on a fixed frame budget.
package main

import (
	"bytes"
	"errors"
	"flag"
	"fmt"
	"log"
	"slices"
	"strconv"
	"strings"
	"time"
	"unicode"
	"unicode/utf8"

	"github.com/RealDeuce/OpenDoors/go/examples/internal/storage"
	"github.com/RealDeuce/OpenDoors/go/opendoors"
)

type run struct {
	player, left, width, direction int
	score, seed                    uint32
}

func newRun(seed uint32) run { return run{player: 20, left: 5, width: 30, direction: 1, seed: seed} }

func (r *run) steer(k opendoors.Key) {
	switch {
	case k.Code == opendoors.KeyLeft || k.Rune == 'a' || k.Rune == 'A':
		r.player = max(0, r.player-1)
	case k.Code == opendoors.KeyRight || k.Rune == 'd' || k.Rune == 'D':
		r.player = min(39, r.player+1)
	}
}

func (r *run) advance() bool {
	// Same reproducible course as the Rust game for a given seed.
	r.seed = r.seed*1664525 + 1013904223
	if r.seed < ^uint32(0)/10 {
		r.direction = -r.direction
	}
	next := r.left + r.direction
	if next < 0 || next+r.width >= 40 {
		r.direction = -r.direction
	}
	r.left += r.direction
	if r.player <= r.left || r.player >= r.left+r.width {
		return false
	}
	r.score++
	if r.score%100 == 0 && r.width > 4 {
		r.width--
	}
	return true
}

func (r run) line() string {
	b := bytes.Repeat([]byte(" "), 40)
	wall := byte('/')
	if r.direction == 1 {
		wall = '\\'
	}
	b[r.left], b[r.left+r.width] = wall, wall
	b[r.player] = 'o'
	return string(b)
}

type score struct {
	points uint32
	name   string
}

type scores []score

func (s *scores) record(points uint32, name string) {
	name = strings.Map(func(r rune) rune {
		if unicode.IsControl(r) {
			return -1
		}
		return r
	}, name)
	list := append(*s, score{points, name})
	slices.SortStableFunc(list, func(a, b score) int {
		if a.points > b.points {
			return -1
		}
		if a.points < b.points {
			return 1
		}
		return 0
	})
	*s = list[:min(len(list), 15)]
}

func (s scores) encode() []byte {
	var b bytes.Buffer
	b.WriteString("SKI1\n")
	for _, row := range s {
		fmt.Fprintf(&b, "%d\t%s\n", row.points, row.name)
	}
	return b.Bytes()
}

func parse(data []byte) (scores, error) {
	if len(data) == 0 {
		return nil, nil
	}
	bad := errors.New("invalid Ski score record")
	if !utf8.Valid(data) || data[len(data)-1] != '\n' {
		return nil, bad
	}
	text := strings.ReplaceAll(string(data), "\r\n", "\n")
	lines := strings.Split(strings.TrimSuffix(text, "\n"), "\n")
	if lines[0] != "SKI1" || len(lines) > 16 {
		return nil, bad
	}
	var list scores
	for _, line := range lines[1:] {
		n, name, ok := strings.Cut(line, "\t")
		points, err := strconv.ParseUint(n, 10, 32)
		if !ok || err != nil || strings.IndexFunc(name, unicode.IsControl) >= 0 {
			return nil, bad
		}
		list = append(list, score{uint32(points), name})
	}
	return list, nil
}

func highScores(d *opendoors.Door, update *score) (scores, error) {
	const file = "ski-rust.tsv"
	var list scores
	err := d.WithReservation("SkiScores", 10*time.Second, func() error {
		data, err := storage.Load(file, 8192)
		if err != nil {
			return err
		}
		list, err = parse(data)
		if err != nil || update == nil {
			return err
		}
		list.record(update.points, update.name)
		return storage.Replace(file, list.encode())
	})
	return list, err
}

func (r *run) race(d *opendoors.Door) error {
	for {
		end := time.Now().Add(100 * time.Millisecond)
		if err := d.Printf("%s Score %d  Player %d\n", r.line(), r.score, r.player); err != nil {
			return err
		}
		for left := time.Until(end); left > 0; left = time.Until(end) {
			event, ok, err := d.ReadEventTimeout(left)
			if err != nil {
				return err
			}
			if !ok {
				break
			}
			switch event.Key.Rune {
			case 'q', 'Q', 27:
				return nil
			default:
				r.steer(event.Key)
			}
		}
		if !r.advance() {
			return d.Println("Off the course!")
		}
	}
}

func play(d *opendoors.Door) error {
	term, err := d.Terminal()
	if err != nil {
		return err
	}
	user, err := d.User()
	if err != nil {
		return err
	}
	list, err := highScores(d, nil)
	if err != nil {
		return err
	}
	if term.ANSI {
		if err := d.ClearScreen(); err != nil {
			return err
		}
	}
	if err := d.Println("Ski   High scores"); err != nil {
		return err
	}
	for _, row := range list {
		if err := d.Printf("%7d   %s\n", row.points, row.name); err != nil {
			return err
		}
	}
	if err := d.Println("Steer with arrows or A/D. Press Q to quit."); err != nil {
		return err
	}
	if term.ANSI {
		if err := d.SetColor(opendoors.LightCyan, opendoors.Black); err != nil {
			return err
		}
	}
	r := newRun(uint32(time.Now().Nanosecond()))
	if err := r.race(d); err != nil {
		return err
	}
	if term.ANSI {
		if err := d.SetAttribute(7); err != nil {
			return err
		}
	}
	if _, err := highScores(d, &score{r.score, user.Name}); err != nil {
		return err
	}
	return d.Printf("Final score %d\n", r.score)
}

func main() {
	cfg := opendoors.Config{Program: "Ski", Version: "1.0", Registry: "ski-rust.syn"}
	cfg.RegisterFlags(flag.CommandLine)
	flag.Parse()
	if err := cfg.Run(play); err != nil {
		log.Fatal(err)
	}
}
