package opendoors

import "testing"

func TestRecordEncoding(t *testing.T) {
	for enc, want := range map[Encoding]string{UTF8: "é", CP437: "\x82"} {
		b, err := enc.Encode("é")
		if err != nil || string(b) != want {
			t.Fatal(b, err)
		}
		if s, err := enc.Decode(b); err != nil || s != "é" {
			t.Fatal(s, err)
		}
	}
	if _, err := UTF8.Decode([]byte{255}); err != ErrEncoding {
		t.Fatal(err)
	}
	if _, err := CP437.Encode("☃"); err != ErrEncoding {
		t.Fatal(err)
	}
	if _, err := DefaultEncoding.Encode(""); err != ErrInvalidParameter {
		t.Fatal(err)
	}
}
