// Grand Slalom demonstrates timed input, terminal graphics and a shared
// high-score table. Course positions are one-based, as in ex_ski.c.
package main

import (
	"flag"
	"fmt"
	"log"
	"math"
	"os"
	"time"

	"github.com/RealDeuce/OpenDoors/v6/go/examples/internal/display"
	"github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

const (
	frameTime   = 100 * time.Millisecond
	shrinkAfter = 100
	exitLevel   = 10
)

type run struct {
	player, left, right, direction int
	score, seed                    uint32
}

func newRun(seed uint32) run {
	return run{player: 17, left: 1, right: 32, direction: 1, seed: seed}
}

func (r *run) steer(k opendoors.Key) {
	switch {
	case k.Code == opendoors.KeyLeft || k.Rune == 'q' || k.Rune == 'Q' || k.Rune == 'a' || k.Rune == 'A':
		r.player--
	case k.Code == opendoors.KeyRight || k.Rune == 'w' || k.Rune == 'W' || k.Rune == 'd' || k.Rune == 'D':
		r.player++
	}
}

// Use the same reproducible sequence as the Rust game for a given seed.
func (r *run) percent() uint32 {
	r.seed = r.seed*1664525 + 1013904223
	return r.seed / (^uint32(0)/100 + 1)
}

// A turn takes a frame. Every hundred frames one bank moves inward.
func (r *run) moveCourse() bool {
	if r.percent() < 10 {
		r.direction = -r.direction
	} else {
		r.left += r.direction
		r.right += r.direction
	}
	shrink := (r.score+1)%shrinkAfter == 0
	if shrink {
		if r.percent() < 50 {
			r.left++
		} else {
			r.right--
		}
	}
	if r.left < 1 {
		r.direction = 1
		r.left++
		r.right++
	} else if r.right > 79 {
		r.direction = -1
		r.left--
		r.right--
	}
	return shrink
}

func (r *run) advance() bool {
	if r.player <= r.left || r.player >= r.right {
		return false
	}
	r.score++
	return true
}

// Emulate cursor movement locally as well as sending it to the caller.
func move(d *opendoors.Door, columns int, direction byte) error {
	return d.WriteEmulated(fmt.Appendf(nil, "\x1b[%02d%c", columns, direction), opendoors.OutputBoth)
}

func (r run) draw(d *opendoors.Door, ansi, avatar bool) error {
	if ansi && r.left > 1 {
		if err := move(d, r.left-1, 'C'); err != nil {
			return err
		}
	} else if err := d.Repeat(' ', r.left-1); err != nil {
		return err
	}

	edge, snow, skier := "\\", ' ', "o"
	if ansi || avatar {
		if err := d.SetColor(opendoors.White, opendoors.Red); err != nil {
			return err
		}
		edge, snow, skier = "▀", '█', "■"
	} else if r.direction < 0 {
		edge = "/"
	}
	if err := d.Print(edge); err != nil {
		return err
	}
	if err := d.Repeat(snow, r.player-r.left-1); err != nil {
		return err
	}
	if err := d.Print(skier); err != nil {
		return err
	}
	if err := d.Repeat(snow, r.right-r.player-1); err != nil {
		return err
	}
	return d.Print(edge)
}

func (r *run) race(d *opendoors.Door) error {
	settings, err := d.Settings()
	if err != nil {
		return err
	}
	ansi, avatar := settings.Caller.ANSI != 0, settings.Caller.Avatar != 0
	if ansi || avatar {
		if err := d.SetColor(opendoors.White, opendoors.Black); err != nil {
			return err
		}
	}
	if err := d.ClearScreen(); err != nil {
		return err
	}
	for {
		// Charge drawing and all keystrokes to the same frame deadline.
		end := time.Now().Add(frameTime)
		if err := r.draw(d, ansi, avatar); err != nil {
			return err
		}
		backup := r.right - r.player + 1
		if r.moveCourse() {
			if err := d.Print("\a"); err != nil {
				return err
			}
		}
		for left := time.Until(end); left > 0; left = time.Until(end) {
			event, ok, err := d.ReadEventTimeout(left)
			if err != nil {
				return err
			}
			if !ok {
				break
			}
			r.steer(event.Key)
		}
		if !r.advance() {
			return nil
		}
		if ansi {
			// Replace the skier we drew before processing this frame's input.
			if err := move(d, backup, 'D'); err != nil {
				return err
			}
			if err := d.SetColor(opendoors.White, opendoors.Grey); err != nil {
				return err
			}
			if err := d.Print("▓"); err != nil {
				return err
			}
			if err := d.SetColor(opendoors.White, opendoors.Black); err != nil {
				return err
			}
		}
		if err := d.Println(); err != nil {
			return err
		}
	}
}

func game(d *opendoors.Door) error {
	r := newRun(uint32(time.Now().UnixNano()))
	if err := r.race(d); err != nil {
		return err
	}
	if err := display.Markup(d, "`dark grey on black`"); err != nil {
		return err
	}
	if err := d.ClearScreen(); err != nil {
		return err
	}
	if err := display.Markup(d, "`bright red`       !!! Game Over !!!\n\r\n\r"+
		"`dark green`You have veered off the course!\n\r\n\r"); err != nil {
		return err
	}
	if err := d.Printf("Your Score is: %d\n", r.score); err != nil {
		return err
	}
	user, err := d.User()
	if err != nil {
		return err
	}
	now := time.Now().Unix()
	if now < 0 || now > math.MaxUint32 {
		return d.Println("Unable to represent the play date.")
	}
	_, ranked, err := highScores(d, &score{r.score, user.Name, uint32(now)})
	if err != nil {
		return scoreError(d, err)
	}
	if ranked {
		return d.Println("Congratulations! You have made it to the high score list!")
	}
	return nil
}

// Use bright red for the rule running through the white block letters.
const red = "`bright red`"
const white = "`bright white`"
const banner = white + "                █▀▀ █▀▄ █▀▄ █▄ █ █▀▄   █▀▀ █   █▀█ █   █▀█ █▀█▀█\n\r" +
	red + "────────────────" + white + "█▀█" + red + "─" + white + "█▀▄" + red + "─" +
	white + "█▀█" + red + "─" + white + "█" + red + "─" + white + "▀█" + red + "─" +
	white + "█" + red + "─" + white + "█" + red + "───" + white + "▀▀█" + red + "─" +
	white + "█" + red + "───" + white + "█▀█" + red + "─" + white + "█" + red + "───" +
	white + "█" + red + "─" + white + "█" + red + "─" + white + "█" + red + "─" +
	white + "█" + red + "─" + white + "█" + red + "───────────────\n\r" +
	"`bright white`                ▀▀▀ ▀ ▀ ▀ ▀ ▀  ▀ ▀▀    ▀▀▀ ▀▀▀ ▀ ▀ ▀▀▀ ▀▀▀ ▀ ▀ ▀\n\r\n\r"

const menu = "`dark green`Prepare yourself for the challenge of Grand Slalom downhill skiing!\n\r\n\r" +
	"When `flashing dark green`playing`dark green` the game, press:\n\r" +
	"          [`bright green`Q`dark green`] key to ski left\n\r" +
	"          [`bright green`W`dark green`] key to ski right\n\r\n\r" +
	"All that you have to do is ski within the slalom course.\n\r" +
	"It may sound easy - but be warned - it gets harder as you go!\n\r" +
	"(Each time you hear the beep, the course becomes a bit narrower.)\n\r\n\r" +
	"`bright white`Now, press [ENTER] to begin game, [H] to view High Scores, [E] to Exit: "

func play(d *opendoors.Door) error {
	for {
		if err := d.ClearScreen(); err != nil {
			return err
		}
		if err := display.Markup(d, banner); err != nil {
			return err
		}
		if err := display.Markup(d, menu); err != nil {
			return err
		}
		key, err := display.Choice(d, "HE\r")
		if err != nil {
			return err
		}
		action := "return to menu"
		switch key {
		case 'E':
			if err := d.PrintMarkup("\n\rGoodbye from SKIGAME!\n\r"); err != nil {
				return err
			}
			return d.Finish(exitLevel, false)
		case 'H':
			action = "continue"
			err = showScores(d)
		case '\r':
			err = game(d)
		}
		if err != nil {
			return err
		}
		if err := display.Markup(d, "\n\r`bright white`Press [ENTER]/[RETURN] to "+action+": "); err != nil {
			return err
		}
		if _, err := display.Choice(d, "\r"); err != nil {
			return err
		}
	}
}

func main() {
	cfg := opendoors.ConfigEx{Config: opendoors.Config{
		Program: "Grand Slalom", Version: "Version 6.00", Registry: "ski-rust.syn",
		// The shared table can contain names outside the CP437 display set.
		// Substitute missing glyphs on screen and keep the UTF-8 records intact.
		EncodingErrors: opendoors.Replace,
	}}
	cfg.RegisterFlags(flag.CommandLine)
	flag.Parse()
	if err := cfg.Run(play); err != nil {
		log.Fatal(err)
	}
	// Finish sets the native error level. Go still owns the process exit.
	os.Exit(exitLevel)
}
