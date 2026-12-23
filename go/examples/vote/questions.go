package main

import (
	"errors"
	"fmt"
	"log"
	"strconv"
	"strings"
	"time"

	"github.com/RealDeuce/OpenDoors/v6/go/examples/internal/display"
	"github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

// Keep the file index even when filtering out questions or changing pages.
// The same index selects the question record and the caller's vote flag.
type question struct {
	index int
	title string
}

func (p poll) choices(results bool) ([]question, int, error) {
	flags := make([]byte, questions.limit)
	if err := p.user(func(u []byte) error {
		copy(flags, u[36:])
		return nil
	}); err != nil {
		return nil, 0, err
	}
	var rows []byte
	_, err := questions.access(p.door, func(data *[]byte) error {
		rows = *data
		return nil
	})
	if err != nil {
		return nil, 0, err
	}
	count := len(rows) / questions.size
	var list []question
	for index := range count {
		voted := flags[index] != 0
		if (!results && voted) || (results && !voted && !p.viewUnanswered) {
			continue
		}
		start := index * questions.size
		title, err := p.encoding.Decode(field(rows[start : start+72]))
		if err != nil {
			return nil, 0, err
		}
		list = append(list, question{index, title})
	}
	return list, count, nil
}

const pageKeys = "123456789ABCDEFGH"

func (p poll) choose(list []question, results bool, page *int) (int, error) {
	title := "                              Vote On A Question"
	if results {
		title = "                                 View Results"
	}
	last := (len(list) - 1) / len(pageKeys)
	*page = min(*page, last)
	for {
		if err := p.door.ClearScreen(); err != nil {
			return -1, err
		}
		if err := p.heading(title); err != nil {
			return -1, err
		}
		start := *page * len(pageKeys)
		items := list[start:min(start+len(pageKeys), len(list))]
		for i, item := range items {
			if err := display.Markup(p.door, fmt.Sprintf("`bright green`%c.`dark green` ", pageKeys[i])); err != nil {
				return -1, err
			}
			// Never interpret text supplied by a caller as color markup.
			if err := p.door.Println(item.title); err != nil {
				return -1, err
			}
		}
		keys := pageKeys[:len(items)] + "Q"
		prompt := fmt.Sprintf("\r\n`bright white`[Page %d]  Choose a question or", *page+1)
		if *page < last {
			keys += "N"
			prompt += " [N]ext page,"
		}
		if *page > 0 {
			keys += "P"
			prompt += " [P]revious page,"
		}
		if err := display.Markup(p.door, prompt+" [Q]uit.\r\n"); err != nil {
			return -1, err
		}
		key, err := p.door.Answer(keys)
		if err != nil {
			return -1, err
		}
		switch key {
		case 'Q':
			return -1, nil
		case 'N':
			*page++
		case 'P':
			*page--
		default:
			return items[strings.IndexRune(pageKeys, key)].index, nil
		}
	}
}

func (p *poll) browse(results bool) error {
	page := 0
	for {
		list, count, err := p.choices(results)
		if err != nil {
			return err
		}
		if len(list) == 0 {
			switch {
			case count == 0:
				return p.pause("No questions have been created so far.")
			case results:
				return p.pause("There are no questions that you have voted on.")
			default:
				return p.pause("You have voted on all the questions.")
			}
		}
		index, err := p.choose(list, results, &page)
		if err != nil || index < 0 {
			return err
		}

		// Other nodes may have added answers while the menu was on screen.
		var row []byte
		_, err = questions.access(p.door, func(data *[]byte) error {
			if index >= len(*data)/questions.size {
				return badRecord
			}
			row = (*data)[index*questions.size : (index+1)*questions.size]
			return nil
		})
		if err != nil {
			return err
		}
		if !results {
			answer, extra, err := p.answer(row)
			if err != nil || answer < 0 {
				return err
			}
			row, err = p.cast(index, row, answer, extra)
			if errors.Is(err, duplicate) {
				return p.pause("Already voted on this question.")
			}
			if errors.Is(err, failedWrite) {
				log.Print(err)
				return p.pause("Unable to write question to file.")
			}
			if err != nil {
				return err
			}
			p.voted++
		}
		if err := p.results(row); err != nil {
			return err
		}
	}
}

func (p poll) title(q []byte) error {
	if err := p.door.ClearScreen(); err != nil {
		return err
	}
	title, err := p.encoding.Decode(field(q[:72]))
	if err != nil {
		return err
	}
	if err := display.Markup(p.door, "`bright red`"); err != nil {
		return err
	}
	return p.door.Println(title)
}

func (p poll) answer(q []byte) (int, []byte, error) {
	d := p.door
	n := int(number(q, answerCount))
	allow := number(q, open) == 1 && n < 15
	prompt := "\r\n`bright white`Enter answer number, "
	if allow {
		prompt += "[A] to add your own response, "
	}
	for {
		if err := p.title(q); err != nil {
			return -1, nil, err
		}
		for i := range n {
			answer, err := p.encoding.Decode(field(slot(q, i)))
			if err != nil {
				return -1, nil, err
			}
			if err := display.Markup(d, fmt.Sprintf("\r\n`bright green`%d. `dark green`", i+1)); err != nil {
				return -1, nil, err
			}
			if err := d.Print(answer); err != nil {
				return -1, nil, err
			}
		}
		if err := display.Markup(d, prompt+"[Q] to quit: `dark green`"); err != nil {
			return -1, nil, err
		}
		input, err := d.ReadLine(2)
		if err != nil || strings.EqualFold(input, "q") {
			return -1, nil, err
		}
		if allow && strings.EqualFold(input, "a") {
			if err := display.Markup(d, "`bright green`Please enter your new answer:\r\n`dark green`[------------------------------]\r\n "); err != nil {
				return -1, nil, err
			}
			text, err := d.ReadLine(30)
			if err != nil {
				return -1, nil, err
			}
			if text != "" {
				extra, err := p.encoding.Encode(text)
				return n, extra, err
			}
		} else if i, err := strconv.Atoi(input); err == nil && i >= 1 && i <= n {
			return i - 1, nil, nil
		}
		if err := p.pause("That is not a valid response."); err != nil {
			return -1, nil, err
		}
	}
}

// The C graph uses the whole percentage, then scales it to 31 columns.
func resultBar(count, votes uint32) (int, int) {
	if votes == 0 {
		return 0, 0
	}
	percent := int(uint64(min(count, votes)) * 100 / uint64(votes))
	return percent, percent * 31 / 100
}

func (p poll) results(q []byte) error {
	d := p.door
	votes := number(q, total)
	if votes == 0 {
		return p.pause("Nobody has voted on this question yet.")
	}
	if err := p.title(q); err != nil {
		return err
	}
	raw := field(q[624:660])
	author, err := p.encoding.Decode(raw)
	if p.encoding == opendoors.UTF8 {
		if errors.Is(err, opendoors.ErrEncoding) {
			author, err = opendoors.CP437.Decode(raw)
		} else if err == nil {
			// V6 screen cells are CP437 even on a UTF-8 connection.
			author, err = opendoors.CP437.Decode(creatorBytes(author, opendoors.CP437))
		}
	}
	if err != nil {
		return err
	}
	created := time.Unix(int64(number(q, 660)), 0)
	if err := display.Markup(d, "`dark red`"); err != nil {
		return err
	}
	if err := d.Printf("Question created by %s on %s\n", author, created.Format(time.ANSIC)); err != nil {
		return err
	}
	if err := display.Markup(d, "`bright green`Response                        Votes  Percent  Graph\r\n`dark green`"); err != nil {
		return err
	}
	if err := p.rule(); err != nil {
		return err
	}
	bar := '='
	if p.graphics {
		bar = '▄'
	}
	for i := range int(number(q, answerCount)) {
		label, err := p.encoding.Decode(field(slot(q, i)))
		if err != nil {
			return err
		}
		count := number(q, counts+4*i)
		percent, width := resultBar(count, votes)
		if err := d.Printf("%-30.30s  %-5d  %3d%%     ", label, count, percent); err != nil {
			return err
		}
		if err := display.Markup(d, "`bright white`"); err != nil {
			return err
		}
		if err := d.Repeat(bar, width); err != nil {
			return err
		}
		if err := display.Markup(d, "\r\n`dark green`"); err != nil {
			return err
		}
	}
	if err := p.rule(); err != nil {
		return err
	}
	if err := d.Printf("                         TOTAL: %d\n\n", votes); err != nil {
		return err
	}
	return p.pause("")
}
