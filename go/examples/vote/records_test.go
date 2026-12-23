package main

import (
	"bytes"
	"strings"
	"testing"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

func TestCreator(t *testing.T) {
	if got := creatorBytes("José🙂", opendoors.CP437); string(got) != "Jos\x82?" {
		t.Fatal(got)
	}
	for _, n := range []int{33, 34} {
		prefix := strings.Repeat("x", n)
		want := prefix
		if n == 33 {
			want += "é"
		}
		if got := creatorBytes(prefix+"é", opendoors.UTF8); string(got) != want {
			t.Fatal(got)
		}
	}
}

func TestRecords(t *testing.T) {
	data := []byte{}
	u, err := findUser(&data, []byte("Jos\x82"))
	if err != nil || len(data) != 236 || !bytes.Equal(u[:5], []byte("Jos\x82\x00")) {
		t.Fatal(err)
	}
	u[5] = 90
	same, err := findUser(&data, []byte("Jos\x82"))
	if err != nil || same[5] != 90 || len(data) != 236 {
		t.Fatal(err)
	}
	u[36] = 2
	if users.validate(data) == nil {
		t.Fatal("accepted invalid flag")
	}
	q, err := newQuestion([]byte("Title"), [][]byte{[]byte("Yes")}, []byte("Me"), 0x12345678, true)
	if err != nil || len(q) != 664 || q[660] != 0x78 || q[623] != 0 || q[620] != 1 || q[624] != 'M' || questions.validate(q) != nil {
		t.Fatal(err, q)
	}
	i, err := appendAnswer(q, []byte("No"))
	if err != nil || i != 1 || increment(q, i) != nil || q[560] != 1 || q[616] != 1 {
		t.Fatal(err)
	}
	put(q, 616, ^uint32(0))
	if increment(q, i) == nil || q[560] != 1 {
		t.Fatal("overflow changed count")
	}
	put(q, 620, 0)
	if _, err := appendAnswer(q, []byte("More")); err == nil {
		t.Fatal("closed question")
	}
	put(q, 552, 16)
	if questions.validate(q) == nil || questions.validate(q[1:]) == nil || users.validate(data[1:]) == nil {
		t.Fatal("bad record")
	}
	for _, bad := range [][]byte{bytes.Repeat([]byte("x"), 72), []byte("a\x00b")} {
		if _, err := newQuestion(bad, [][]byte{[]byte("Y")}, nil, 0, false); err == nil {
			t.Fatal("bad field")
		}
	}
}

func TestResults(t *testing.T) {
	for _, tt := range []struct {
		count, votes   uint32
		percent, width int
	}{
		{1, 3, 33, 10}, {2, 3, 66, 20}, {1, 100, 1, 0}, {0, 0, 0, 0},
		{^uint32(0), ^uint32(0), 100, 31},
	} {
		pct, width := resultBar(tt.count, tt.votes)
		if pct != tt.percent || width != tt.width {
			t.Fatalf("%d/%d got %d%% and %d columns", tt.count, tt.votes, pct, width)
		}
	}
}
