package opendoors

import "testing"

func TestRecordEncoding(t *testing.T) {
	if FitText(" A\000BC ", 2, 0) != "AB" {
		t.Fatal("ASCII")
	}
	if FitText("李明", 1, '?') != "?" {
		t.Fatal("replacement")
	}
	if FitText(" é🔑\x00Z", 2, 0) != "éZ" || FitText("X", -1, 0) != "" {
		t.Fatal("fit")
	}
	if got := EncodeCP437("é🔑\x00!", '*'); string(got) != "\x82*\x00!" {
		t.Fatalf("replace: %x", got)
	}
	if got := EncodeCP437("é🔑\x00!", 0); string(got) != "\x82\x00!" {
		t.Fatalf("omit: %x", got)
	}
	if got := EncodeCP437("\xe2\x80X", '#'); string(got) != "#X" {
		t.Fatalf("malformed: %x", got)
	}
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
