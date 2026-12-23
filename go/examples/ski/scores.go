package main

import (
	"bytes"
	"errors"
	"fmt"
	"log"
	"slices"
	"strconv"
	"strings"
	"time"
	"unicode"
	"unicode/utf8"

	"github.com/RealDeuce/OpenDoors/v6/go/examples/internal/display"
	"github.com/RealDeuce/OpenDoors/v6/go/examples/internal/storage"
	"github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

type score struct {
	points uint32
	name   string
	played uint32 // Unix seconds
}

type scores []score

// Insert ahead of an equal score, including a tie for last place.
func (s *scores) record(entry score) bool {
	i := 0
	for i < len(*s) && (*s)[i].points > entry.points {
		i++
	}
	if i >= 15 {
		return false
	}
	entry.name = strings.Map(func(r rune) rune {
		if unicode.IsControl(r) {
			return -1
		}
		return r
	}, entry.name)
	list := slices.Insert(*s, i, entry)
	*s = list[:min(len(list), 15)]
	return true
}

func (s scores) encode() []byte {
	var b bytes.Buffer
	b.WriteString("SKI2\n")
	for _, row := range s {
		fmt.Fprintf(&b, "%d\t%s\t%d\n", row.points, row.name, row.played)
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
	if lines[0] != "SKI2" || len(lines) > 16 {
		return nil, bad
	}
	var list scores
	for _, line := range lines[1:] {
		n, rest, _ := strings.Cut(line, "\t")
		name, timestamp, ok := strings.Cut(rest, "\t")
		points, err := strconv.ParseUint(n, 10, 32)
		if !ok || err != nil || strings.IndexFunc(name, unicode.IsControl) >= 0 {
			return nil, bad
		}
		played, err := strconv.ParseUint(timestamp, 10, 32)
		if err != nil {
			return nil, bad
		}
		list = append(list, score{uint32(points), name, uint32(played)})
	}
	return list, nil
}

const scoreFile = "ski-rust.tsv"

// Reload under the same reservation used for writing. Never hold the
// reservation during a race or while waiting for input at the scoreboard.
func highScores(d *opendoors.Door, update *score) (list scores, ranked bool, err error) {
	err = d.WithReservation("SkiScores", 10*time.Second, func() error {
		data, err := storage.Load(scoreFile, 8192)
		if err != nil {
			return err
		}
		list, err = parse(data)
		if err != nil {
			return err
		}
		if update != nil && list.record(*update) {
			if err := storage.Replace(scoreFile, list.encode()); err != nil {
				return err
			}
			ranked = true
		}
		return nil
	})
	return list, ranked, err
}

func showScores(d *opendoors.Door) error {
	if err := d.ClearScreen(); err != nil {
		return err
	}
	list, _, err := highScores(d, nil)
	if err != nil {
		return scoreError(d, err)
	}
	if err := display.Markup(d, "`bright green`Player                            Score     Record Date\r\n`dark green`"); err != nil {
		return err
	}
	if err := d.Repeat('─', 79); err != nil {
		return err
	}
	for _, row := range list {
		if row.points == 0 {
			break
		}
		date := time.Unix(int64(row.played), 0).Format("January 02, 2006 at 03:04PM")
		if err := d.Printf("\n%-32.32s  %-8d  %s", row.name, row.points, date); err != nil {
			return err
		}
	}
	return d.Println("\n" + strings.Repeat("─", 79))
}

func scoreError(d *opendoors.Door, err error) error {
	if errors.Is(err, opendoors.ErrSessionEnded) {
		return err
	}
	log.Print(err)
	return display.Markup(d, "`bright red`Unable to access high score file!\r\n")
}
