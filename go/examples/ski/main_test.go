package main

import (
	"strings"
	"testing"

	"github.com/RealDeuce/OpenDoors/go/opendoors"
)

func TestRun(t *testing.T) {
	r := newRun(1)
	r.steer(opendoors.Key{Rune: 'a'})
	if r.player != 19 || !r.advance() || r.left != 6 || r.score != 1 || r.line()[19] != 'o' {
		t.Fatal(r)
	}
	r.steer(opendoors.Key{Code: opendoors.KeyRight})
	r.score = 99
	if r.player != 20 || !r.advance() || r.width != 29 {
		t.Fatal(r)
	}
	for range 50 {
		r.steer(opendoors.Key{Code: opendoors.KeyLeft})
	}
	if r.player != 0 || r.advance() || r.score != 100 {
		t.Fatal(r)
	}
}

func TestScores(t *testing.T) {
	var s scores
	for i := range 21 {
		s.record(uint32(i), "A\tñ\n")
	}
	data := s.encode()
	if !strings.HasPrefix(string(data), "SKI1\n20\tAñ\n") {
		t.Fatal(string(data))
	}
	got, err := parse(data)
	if err != nil || len(got) != 15 || got[14].points != 6 {
		t.Fatal(got, err)
	}
	for _, bad := range []string{"SKI2\n", "SKI1\n1\tx", "SKI1\n4294967296\tx\n", "SKI1\n1\tx\t\n", "SKI1\n1\t\xff\n", string(data) + "0\tx\n"} {
		if _, err := parse([]byte(bad)); err == nil {
			t.Fatalf("accepted %q", bad)
		}
	}
}
