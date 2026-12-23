// Package display handles the examples' optional color and Enter prompts.
package display

import (
	"errors"
	"strings"
	"unicode"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

// Markup is for trusted program text. On plain terminals the text is
// displayed even when a change of color reports ErrNoANSI.
func Markup(d *opendoors.Door, text string) error {
	err := d.PrintMarkup(text)
	if errors.Is(err, opendoors.ErrNoANSI) {
		return nil
	}
	return err
}

// Choice accepts Enter as well as the printable keys supported by Door.Answer.
// Include '\r' in keys to accept either line ending.
func Choice(d *opendoors.Door, keys string) (rune, error) {
	for {
		k, err := d.ReadKey()
		if err != nil {
			return 0, err
		}
		r := unicode.ToUpper(k.Rune)
		if r == '\n' {
			r = '\r'
		}
		if strings.ContainsRune(keys, r) {
			return r, nil
		}
	}
}
