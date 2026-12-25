// Vote uses the same records and reservation names as ex_vote.c.
// Only the door callback reads input, draws menus or updates the files.
package main

import (
	"errors"
	"flag"
	"fmt"
	"log"
	"math"
	"strings"
	"time"

	"github.com/RealDeuce/OpenDoors/v6/go/examples/internal/display"
	"github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

type poll struct {
	door                     *opendoors.Door
	caller                   []byte
	creator                  []byte
	encoding                 opendoors.Encoding
	graphics, viewUnanswered bool
	voted                    int
}

func (p poll) pause(message string) error {
	if message != "" {
		if err := p.door.Println(message); err != nil {
			return err
		}
	}
	if err := display.Markup(p.door, "`bright white`Press [ENTER] to continue.\n\r"); err != nil {
		return err
	}
	_, err := display.Choice(p.door, "\r")
	return err
}

func (p poll) rule() error {
	line := '-'
	if p.graphics {
		line = '─'
	}
	if err := p.door.Repeat(line, 79); err != nil {
		return err
	}
	return p.door.PrintMarkup("\n\r")
}

func (p poll) heading(title string) error {
	if err := display.Markup(p.door, "`bright red`"+title+"\n\r`dark red`"); err != nil {
		return err
	}
	return p.rule()
}

func (p poll) confirm(label string) (bool, error) {
	if err := display.Markup(p.door, label+" (Y/N) `dark green`"); err != nil {
		return false, err
	}
	answer, err := p.door.Answer("YN")
	return answer == 'Y', err
}

func (p poll) add() error {
	d := p.door
	if err := d.ClearScreen(); err != nil {
		return err
	}
	if err := p.heading("                                Add A Question"); err != nil {
		return err
	}
	if err := display.Markup(d, "\n\r`bright green`Enter Your Question (blank line cancels)\n\r"+
		"`dark green`[----------------------------------------------------------------------]\n\r "); err != nil {
		return err
	}
	title, err := d.ReadLine(70)
	if err != nil || title == "" {
		return err
	}
	text, err := p.encoding.Encode(title)
	if err != nil {
		return err
	}
	if err := display.Markup(d, "\n\r`bright green`Enter Possible Answers (blank line when done)\n\r"+
		"`dark green`   [------------------------------]\n\r"); err != nil {
		return err
	}
	var answers [][]byte
	for len(answers) < 15 {
		if err := display.Markup(d, fmt.Sprintf("`bright green`%2d: `dark green`", len(answers)+1)); err != nil {
			return err
		}
		answer, err := d.ReadLine(30)
		if err != nil {
			return err
		}
		if answer == "" {
			break
		}
		b, err := p.encoding.Encode(answer)
		if err != nil {
			return err
		}
		answers = append(answers, b)
	}
	if len(answers) == 0 {
		return nil
	}
	allow, err := p.confirm("\n\r`bright green`Should voters be able to add their own options?")
	if err != nil {
		return err
	}
	response := "No"
	if allow {
		response = "Yes"
	}
	if save, err := p.confirm(response + "\n\r\n\r`bright green`Do you wish to save this new question?"); err != nil || !save {
		return err
	}
	now := time.Now().Unix()
	if now < 0 || now > math.MaxUint32 {
		return p.pause("Unable to represent the question creation time.")
	}
	row, err := newQuestion(text, answers, p.creator, uint32(now), allow)
	if err != nil {
		return err
	}
	full := errors.New("question file full")
	committed, err := questions.access(d, func(data *[]byte) error {
		if len(*data) >= questions.size*questions.limit {
			return full
		}
		*data = append(*data, row...)
		return nil
	})
	if errors.Is(err, full) {
		return p.pause(fmt.Sprintf("Cannot add another question, Vote is limited to %d questions.", questions.limit))
	}
	if err != nil && !committed {
		log.Print(err)
		return p.pause("Unable to write to question file.")
	}
	if err != nil {
		return err
	}
	return d.Log("User adding questions: " + title)
}

const menu = "\n\r\n\r`dark green`" +
	"                        [`bright green`V`dark green`] Vote on a question\n\r\n\r" +
	"                        [`bright green`R`dark green`] View the results of question\n\r\n\r" +
	"                        [`bright green`A`dark green`] Add a new question\n\r\n\r" +
	"                        [`bright green`P`dark green`] Page system operator for chat\n\r\n\r" +
	"                        [`bright green`E`dark green`] Exit door and return to the BBS\n\r\n\r" +
	"                        [`bright green`H`dark green`] End call (hangup)\n\r\n\r\n\r" +
	"`bright white`Press the key corresponding to the option of your choice."

func (p poll) mainMenu() (rune, error) {
	const keys = "VRAPEH"
	d := p.door
	if err := d.ClearScreen(); err != nil {
		return 0, err
	}
	// A sysop can supply a VOTE display file instead of the built-in menu.
	key, found, err := d.Menu("VOTE", keys)
	if err != nil || found {
		return key, err
	}
	if err := p.heading("                     Vote - OpenDoors 6.00 example program"); err != nil {
		return 0, err
	}
	left, err := d.TimeRemaining()
	if err != nil {
		return 0, err
	}
	minutes := int(left.Duration / time.Minute)
	if left.AtMaximum {
		// The C menu shows the saturated V6 minute counter verbatim.
		minutes = math.MaxInt16
	}
	if err := display.Markup(d, menu+fmt.Sprintf(" (%d mins)", minutes)+"\n\r`dark green`"); err != nil {
		return 0, err
	}
	return d.Answer(keys)
}

func (p *poll) run(d *opendoors.Door) (err error) {
	user, err := d.User()
	if err != nil {
		return err
	}
	term, err := d.Terminal()
	if err != nil {
		return err
	}
	settings, err := d.Settings()
	if err != nil {
		return err
	}
	p.door, p.caller, p.encoding = d, user.NameBytes(), term.Encoding
	p.creator = creatorBytes(user.Name, term.Encoding)
	p.graphics = term.ANSI || settings.Caller.Avatar != 0

	// Hooks cannot call Door methods. Log the session total while the door
	// is still live, before either normal cleanup or an explicit hangup.
	hangup := false
	defer func() {
		err = errors.Join(err, d.Log(fmt.Sprintf("User has voted on %d question(s)", p.voted)))
		if hangup {
			err = errors.Join(err, d.Hangup())
		}
	}()

	for _, t := range []table{questions, users} {
		_, err := t.access(d, func(data *[]byte) error {
			if t == users {
				_, err := findUser(data, p.caller)
				return err
			}
			return nil
		})
		if err != nil {
			message := "Unable to access " + t.path + ". File may be locked or full."
			if errors.Is(err, badRecord) {
				message = fmt.Sprintf("%s is not in the portable %d-byte record format.", t.path, t.size)
			}
			return errors.Join(err, d.Log(message), p.pause(message))
		}
	}

	for {
		key, err := p.mainMenu()
		if err != nil {
			return err
		}
		switch key {
		case 'E':
			return d.Println("Returning to BBS, please wait...")
		case 'H':
			hangup, err = p.confirm("\n\rAre you sure you wish to hangup?")
			if hangup {
				return err
			}
		case 'A':
			err = p.add()
		case 'P':
			err = d.PageSysop()
		case 'V', 'R':
			err = p.browse(key == 'R')
		}
		if err != nil {
			return err
		}
	}
}

func main() {
	cfg := opendoors.ConfigEx{Config: opendoors.Config{Program: "Vote", Version: "Version 6.00", Registry: "VOTE.SYN", LogFile: "vote.log"}}
	cfg.RegisterFlags(flag.CommandLine)
	flag.Parse()

	var p poll
	setup := opendoors.Setup{UseDefaultConfig: true, MultiplePersonalities: true}
	setup.Hooks.ConfigLine = func(_ *opendoors.HookContext, key, value string) {
		if strings.EqualFold(key, "ViewUnanswered") {
			switch strings.ToLower(strings.TrimSpace(value)) {
			case "yes":
				p.viewUnanswered = true
			case "no":
				p.viewUnanswered = false
			}
		}
	}
	if err := cfg.RunWith(setup, p.run); err != nil {
		log.Fatal(err)
	}
}
