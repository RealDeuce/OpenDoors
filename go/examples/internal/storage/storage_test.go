package storage

import (
	"os"
	"path/filepath"
	"testing"
)

func TestStorage(t *testing.T) {
	path := filepath.Join(t.TempDir(), "scores")
	if b, err := Load(path, 4); err != nil || len(b) != 0 {
		t.Fatal(b, err)
	}
	if err := Replace(path, []byte("test")); err != nil {
		t.Fatal(err)
	}
	if _, err := Load(path, 3); err == nil {
		t.Fatal("accepted oversized file")
	}
	if err := os.WriteFile(path+".new", []byte("busy"), 0600); err != nil {
		t.Fatal(err)
	}
	if err := Replace(path, []byte("lost")); err == nil {
		t.Fatal("ignored collision")
	}
	for file, want := range map[string]string{path: "test", path + ".new": "busy"} {
		if b, err := Load(file, 4); err != nil || string(b) != want {
			t.Fatal(b, err)
		}
	}
	if err := Replace(filepath.Dir(path), nil); err == nil {
		t.Fatal("replaced directory")
	}
	if _, err := os.Stat(filepath.Dir(path) + ".new"); !os.IsNotExist(err) {
		t.Fatal("left temporary file")
	}
}
