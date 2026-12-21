package main

import (
	"bytes"
	"encoding/binary"
	"errors"
	"math"
	"slices"
	"time"

	"github.com/RealDeuce/OpenDoors/go/examples/internal/storage"
	"github.com/RealDeuce/OpenDoors/go/opendoors"
)

// Offsets match examples/ex_votio.c. Update only the intended fields,
// preserving even the bytes after the terminator in existing records.
type table struct {
	path, lock  string
	size, limit int
}

var (
	users     = table{"vote.usr", "VoteUsers", 236, 30000}
	questions = table{"vote.qst", "VoteQuestions", 664, 200}
	badRecord = errors.New("invalid Vote record")
)

const (
	answerCount = 552
	counts      = 556
	total       = 616
	open        = 620
)

func field(b []byte) []byte {
	end := bytes.IndexByte(b, 0)
	if end < 0 {
		return nil
	}
	return b[:end]
}

func store(dst, src []byte) error {
	if len(src) >= len(dst) || bytes.IndexByte(src, 0) >= 0 {
		return badRecord
	}
	clear(dst)
	copy(dst, src)
	return nil
}

func number(row []byte, offset int) uint32 { return binary.LittleEndian.Uint32(row[offset:]) }
func put(row []byte, offset int, n uint32) { binary.LittleEndian.PutUint32(row[offset:], n) }
func slot(q []byte, i int) []byte          { return q[72+32*i : 104+32*i] }

func (t table) validate(data []byte) error {
	if len(data)%t.size != 0 || len(data) > t.size*t.limit {
		return badRecord
	}
	for row := range slices.Chunk(data, t.size) {
		if t == users {
			if field(row[:36]) == nil {
				return badRecord
			}
			for _, flag := range row[36:] {
				if flag > 1 {
					return badRecord
				}
			}
			continue
		}
		n := number(row, answerCount)
		if field(row[:72]) == nil || field(row[624:660]) == nil || n > 15 || number(row, open) > 1 {
			return badRecord
		}
		for i := range int(n) {
			if field(slot(row, i)) == nil {
				return badRecord
			}
		}
	}
	return nil
}

// access never holds two tickets or prompts while a record is locked.
// committed distinguishes a release failure from a failed replacement.
func (t table) access(d *opendoors.Door, edit func(*[]byte) error) (committed bool, err error) {
	err = d.WithReservation(t.lock, 20*time.Second, func() error {
		data, err := storage.Load(t.path, t.size*t.limit)
		if err != nil {
			return err
		}
		if err = t.validate(data); err != nil {
			return err
		}
		before := bytes.Clone(data)
		if err = edit(&data); err != nil || bytes.Equal(data, before) {
			return err
		}
		if err = t.validate(data); err != nil {
			return err
		}
		if err = storage.Replace(t.path, data); err != nil {
			return err
		}
		committed = true
		return nil
	})
	return committed, err
}

func findUser(data *[]byte, name []byte) ([]byte, error) {
	for row := range slices.Chunk(*data, users.size) {
		if bytes.Equal(field(row[:36]), name) {
			return row, nil
		}
	}
	if len(*data) >= users.size*users.limit {
		return nil, badRecord
	}
	row := make([]byte, users.size)
	if err := store(row[:36], name); err != nil {
		return nil, err
	}
	*data = append(*data, row...)
	return (*data)[len(*data)-users.size:], nil
}

func newQuestion(title []byte, answers [][]byte, caller []byte, created uint32, allow bool) ([]byte, error) {
	q := make([]byte, questions.size)
	if len(answers) == 0 || store(q[:72], title) != nil || store(q[624:660], caller) != nil {
		return nil, badRecord
	}
	put(q, 660, created)
	put(q, open, 1)
	for _, a := range answers {
		if _, err := appendAnswer(q, a); err != nil {
			return nil, err
		}
	}
	if !allow {
		put(q, open, 0)
	}
	return q, nil
}

func appendAnswer(q, text []byte) (int, error) {
	n := number(q, answerCount)
	if n >= 15 || number(q, open) != 1 {
		return 0, badRecord
	}
	i := int(n)
	if err := store(slot(q, i), text); err != nil {
		return 0, err
	}
	put(q, counts+4*i, 0)
	put(q, answerCount, n+1)
	return i, nil
}

func increment(q []byte, i int) error {
	if i < 0 || i >= int(number(q, answerCount)) {
		return badRecord
	}
	offset := counts + 4*i
	a, b := number(q, offset), number(q, total)
	if a == math.MaxUint32 || b == math.MaxUint32 {
		return badRecord
	}
	put(q, offset, a+1)
	put(q, total, b+1)
	return nil
}
