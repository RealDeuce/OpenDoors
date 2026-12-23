package main

import (
	"strings"
	"testing"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

func TestRun(t *testing.T) {
	r := newRun(1)
	if r.left != 1 || r.player != 17 || r.right != 32 {
		t.Fatal(r)
	}
	r.steer(opendoors.Key{Rune: 'Q'})
	if r.player != 16 {
		t.Fatal(r)
	}
	r.steer(opendoors.Key{Rune: 'w'})
	if r.player != 17 {
		t.Fatal(r)
	}
	r.steer(opendoors.Key{Code: opendoors.KeyRight})
	if r.player != 18 {
		t.Fatal(r)
	}
	for range 50 {
		r.steer(opendoors.Key{Code: opendoors.KeyLeft})
	}
	if r.player > r.left {
		t.Fatal(r)
	}
}

func TestScores(t *testing.T) {
	var s scores
	for i := range 21 {
		s.record(score{uint32(i), "A\tñ\n", 100})
	}
	s.record(score{20, "Tied", 200})
	if s[0].name != "Tied" {
		t.Fatal("new scores should win ties", s)
	}
	data := s.encode()
	if !strings.HasPrefix(string(data), "SKI2\n20\tTied\t200\n20\tAñ\t100\n") {
		t.Fatal(string(data))
	}
	got, err := parse(data)
	if err != nil || len(got) != 15 || got[14].points != 7 {
		t.Fatal(got, err)
	}
	if got.record(score{1, "Too low", 100}) {
		t.Fatal("nonqualifying score")
	}
	for _, bad := range []string{
		"SKI1\n1\tx\n", "SKI2\n1\tx\t1", "SKI2\n4294967296\tx\t1\n",
		"SKI2\n1\tx\t\n", "SKI2\n1\t\xff\t2\n", "SKI2\n1\tx\t4294967296\n",
		"SKI2\n1\tx\n", "SKI2\n1\tx\t2\t3\n", string(data) + "0\tx\t1\n",
	} {
		if _, err := parse([]byte(bad)); err == nil {
			t.Fatalf("accepted %q", bad)
		}
	}
}

func TestCourse(t *testing.T) {
	r := newRun(1)
	if r.moveCourse() || r.left != 2 || r.right != 33 || !r.advance() || r.score != 1 {
		t.Fatal(r)
	}
	r.left, r.right = 48, 79
	r.moveCourse()
	if r.left != 48 || r.right != 79 || r.direction != -1 {
		t.Fatal("bounce", r)
	}
	r.score = 99
	if !r.moveCourse() || r.right-r.left != 30 {
		t.Fatal("shrink", r)
	}
	r.player = r.left
	if r.advance() || r.score != 99 {
		t.Fatal("collision", r)
	}
	// A turn reverses direction without moving either edge.
	r = newRun(1972)
	r.moveCourse()
	if r.direction != -1 || r.left != 1 || r.right != 32 {
		t.Fatal("turn", r)
	}
}

func TestScoreDates(t *testing.T) {
	data := "SKI2\n7\tBob\t200\n7\tBob\t100\n"
	list, err := parse([]byte(data))
	if err != nil || string(list.encode()) != data {
		t.Fatal(list, err)
	}
}
