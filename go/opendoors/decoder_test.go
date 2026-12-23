package opendoors

import (
	"math"
	"testing"
	"time"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

func TestDecoder(t *testing.T) {
	var dec decoder
	dec.afterCR[RemoteInput] = true
	for _, tc := range []struct {
		sample native.Sample
		want   Event
		ready  bool
	}{
		{native.Sample{Byte: '\n'}, Event{Key: Key{Rune: '\n'}}, true},
		{native.Sample{Byte: '\n', Remote: true}, Event{}, false},
		{native.Sample{Byte: '\n', Remote: true}, Event{Key: Key{Rune: '\n'}, Source: RemoteInput}, true},
		{native.Sample{Byte: 0xc3, Remote: true}, Event{}, false},
		{native.Sample{Byte: 0x82}, Event{Key: Key{Rune: 'é'}, Source: LocalInput}, true},
		{native.Sample{Byte: 133, Extended: true}, Event{Key: Key{Code: KeyF11}, Source: LocalInput}, true},
		{native.Sample{Byte: 0xa9, Remote: true}, Event{Key: Key{Rune: 'é'}, Source: RemoteInput}, true},
		{native.Sample{Byte: 254, Extended: true}, Event{Key: Key{Code: KeyExtended, Scan: 254}, Source: LocalInput}, true},
	} {
		got, ok, err := dec.accept(tc.sample, true, false, Strict)
		if err != nil || ok != tc.ready || got != tc.want {
			t.Fatal(got, ok, err)
		}
	}
	for _, v := range []time.Duration{0, 1, time.Millisecond, time.Millisecond + 1, (math.MaxUint32 - 1) * time.Millisecond} {
		ms, err := milliseconds(v)
		if err != nil || ms != uint32((v+time.Millisecond-1)/time.Millisecond) {
			t.Fatal(ms, err)
		}
	}
}
