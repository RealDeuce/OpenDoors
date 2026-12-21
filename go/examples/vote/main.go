// Vote shares the original fixed-width files and reservation names with C and Rust.
package main

import (
	"bytes"
	"errors"
	"flag"
	"fmt"
	"log"
	"math"
	"slices"
	"strconv"
	"strings"
	"time"

	"github.com/RealDeuce/OpenDoors/go/opendoors"
)

type poll struct {
	door     *opendoors.Door
	caller   []byte
	encoding opendoors.Encoding
}

func (p poll) prompt(label string, limit int) (string, error) {
	if err := p.door.Print(label); err != nil {
		return "", err
	}
	return p.door.ReadLine(limit)
}

func (p poll) confirm(label string) (bool, error) {
	if err := p.door.Print(label + " [Y/N] "); err != nil {
		return false, err
	}
	answer, err := p.door.Answer("YN")
	return answer == 'Y', err
}

func (p poll) add() error {
	title, err := p.prompt("Question (blank cancels) > ", 70)
	if err != nil || title == "" {
		return err
	}
	text, err := p.encoding.Encode(title)
	if err != nil {
		return err
	}
	var answers [][]byte
	for len(answers) < 15 {
		answer, err := p.prompt(fmt.Sprintf("Answer %d (blank ends) > ", len(answers)+1), 30)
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
	allow, err := p.confirm("Let voters add answers?")
	if err != nil {
		return err
	}
	if save, err := p.confirm("\nSave this question?"); err != nil || !save {
		return err
	}
	now := time.Now().Unix()
	if now < 0 || now > math.MaxUint32 {
		return badRecord
	}
	row, err := newQuestion(text, answers, p.caller, uint32(now), allow)
	if err != nil {
		return err
	}
	_, err = questions.access(p.door, func(data *[]byte) error { *data = append(*data, row...); return nil })
	if err != nil {
		return err
	}
	if err = p.door.Log("Question added"); err != nil {
		return err
	}
	return p.door.Println("\nQuestion saved")
}

func (p poll) show(q []byte, results bool) error {
	title, err := p.encoding.Decode(field(q[:72]))
	if err != nil {
		return err
	}
	if err = p.door.Println(title); err != nil {
		return err
	}
	for i := range int(number(q, answerCount)) {
		answer, err := p.encoding.Decode(field(slot(q, i)))
		if err != nil {
			return err
		}
		if results {
			answer += fmt.Sprintf("   %d", number(q, counts+4*i))
		}
		if err = p.door.Printf("  %d. %s\n", i+1, answer); err != nil {
			return err
		}
	}
	if results {
		return p.door.Printf("Total %d\n", number(q, total))
	}
	return nil
}

func (p poll) choose(results bool) error {
	var rows []byte
	_, err := questions.access(p.door, func(data *[]byte) error { rows = *data; return nil })
	if err != nil {
		return err
	}
	if len(rows) == 0 {
		return p.door.Println("No questions yet.")
	}
	i := 0
	for row := range slices.Chunk(rows, questions.size) {
		i++
		title, err := p.encoding.Decode(field(row[:72]))
		if err != nil {
			return err
		}
		if err = p.door.Printf("%d. %s\n", i, title); err != nil {
			return err
		}
	}
	choice, err := p.prompt("Question number (blank cancels) > ", 3)
	if err != nil {
		return err
	}
	n, err := strconv.Atoi(choice)
	if err != nil || n < 1 || n > i {
		return nil
	}
	q := rows[(n-1)*questions.size : n*questions.size]
	if results {
		return p.show(q, true)
	}
	return p.vote(n-1, q)
}

func (p poll) user(edit func([]byte) error) error {
	_, err := users.access(p.door, func(data *[]byte) error {
		u, err := findUser(data, p.caller)
		if err != nil {
			return err
		}
		return edit(u)
	})
	return err
}

var duplicate = errors.New("already voted")

func (p poll) vote(index int, q []byte) error {
	check := func(u []byte) error {
		if u[36+index] != 0 {
			return duplicate
		}
		return nil
	}
	if err := p.user(check); err != nil {
		if errors.Is(err, duplicate) {
			return p.door.Println("Already voted")
		}
		return err
	}
	if err := p.show(q, false); err != nil {
		return err
	}
	allow := number(q, open) == 1 && number(q, answerCount) < 15
	if allow {
		if err := p.door.Println("[A]dd your own answer"); err != nil {
			return err
		}
	}
	choice, err := p.prompt("Answer number (blank cancels) > ", 2)
	if err != nil {
		return err
	}
	var extra []byte
	var answer int
	if allow && strings.EqualFold(choice, "a") {
		text, err := p.prompt("New answer > ", 30)
		if err != nil || text == "" {
			return err
		}
		extra, err = p.encoding.Encode(text)
		if err != nil {
			return err
		}
	} else {
		n, err := strconv.Atoi(choice)
		if err != nil || n < 1 || n > int(number(q, answerCount)) {
			return nil
		}
		answer = n - 1
	}

	// Recheck after prompting. Another session for this caller may have voted.
	err = p.user(func(u []byte) error {
		if err := check(u); err != nil {
			return err
		}
		u[36+index] = 1
		return nil
	})
	if err != nil {
		if errors.Is(err, duplicate) {
			return p.door.Println("Already voted")
		}
		return err
	}
	committed, err := questions.access(p.door, func(data *[]byte) error {
		if index >= len(*data)/questions.size {
			return badRecord
		}
		row := (*data)[index*questions.size : (index+1)*questions.size]
		if !bytes.Equal(row[:72], q[:72]) {
			return badRecord
		}
		if extra != nil {
			i, err := appendAnswer(row, extra)
			if err != nil {
				return err
			}
			answer = i
		} else if !bytes.Equal(slot(row, answer), slot(q, answer)) {
			return badRecord
		}
		if err := increment(row, answer); err != nil {
			return err
		}
		q = row
		return nil
	})
	if err != nil {
		// V6 has one ticket. Compensate after releasing VoteQuestions.
		if !committed {
			cleanup := p.user(func(u []byte) error { u[36+index] = 0; return nil })
			err = errors.Join(err, cleanup)
		}
		return err
	}
	if err = p.door.Log("Vote recorded"); err != nil {
		return err
	}
	if err = p.door.Println("Vote recorded"); err != nil {
		return err
	}
	return p.show(q, true)
}

func run(d *opendoors.Door) error {
	user, err := d.User()
	if err != nil {
		return err
	}
	term, err := d.Terminal()
	if err != nil {
		return err
	}
	p := poll{d, user.NameBytes(), term.Encoding}
	if _, err := questions.access(d, func(*[]byte) error { return nil }); err != nil {
		return err
	}
	if err := p.user(func([]byte) error { return nil }); err != nil {
		return err
	}
	for {
		const keys = "AVRPE"
		key, found, err := d.Menu("VOTE", keys)
		if err != nil {
			return err
		}
		if !found {
			if err = d.Println("Vote   [A]dd  [V]ote  [R]esults  [P]age operator  [E]xit"); err != nil {
				return err
			}
			key, err = d.Answer(keys)
			if err != nil {
				return err
			}
		}
		switch key {
		case 'E':
			return nil
		case 'A':
			err = p.add()
		case 'P':
			err = d.PageSysop()
		case 'V', 'R':
			err = p.choose(key == 'R')
		}
		if err != nil {
			return err
		}
	}
}

func main() {
	cfg := opendoors.Config{Program: "Vote", Version: "1.0", Registry: "VOTE.SYN", LogFile: "vote.log"}
	cfg.RegisterFlags(flag.CommandLine)
	flag.Parse()
	if err := cfg.Run(run); err != nil {
		log.Fatal(err)
	}
}
