package opendoors

import (
	"strings"
	"unicode/utf8"
)

// Encoding describes the connection. Go text is always UTF-8.
type Encoding uint8

const (
	DefaultEncoding Encoding = iota
	CP437
	UTF8
)

// EncodingErrors controls unrepresentable output and malformed input.
type EncodingErrors uint8

const (
	Strict  EncodingErrors = iota
	Replace                // Substitute '?' on output and U+FFFD on input.
)

// Preserve control characters in the lower half of the code page.
var high = []rune("ÇüéâäàåçêëèïîìÄÅÉæÆôöòûùÿÖÜ¢£¥₧ƒ" +
	"áíóúñÑªº¿⌐¬½¼¡«»░▒▓│┤╡╢╖╕╣║╗╝╜╛┐" +
	"└┴┬├─┼╞╟╚╔╩╦╠═╬╧╨╤╥╙╘╒╓╫╪┘┌█▄▌▐▀" +
	"αßΓπΣσµτΦΘΩδ∞φε∩≡±≥≤⌠⌡÷≈°∙·√ⁿ²■\u00a0")

var codePage = func() map[rune]byte {
	m := make(map[rune]byte, len(high))
	for i, r := range high {
		m[r] = byte(i + 128)
	}
	return m
}()

func encode437(text string, policy EncodingErrors) (string, error) {
	var out strings.Builder
	out.Grow(len(text))
	for _, r := range text {
		if r < utf8.RuneSelf {
			out.WriteByte(byte(r))
		} else if b, ok := codePage[r]; ok {
			out.WriteByte(b)
		} else if policy == Replace {
			out.WriteByte('?')
		} else {
			return "", ErrEncoding
		}
	}
	return out.String(), nil
}

func character(b byte) rune {
	if b < 128 {
		return rune(b)
	}
	return high[b-128]
}

func decode437(raw string) string {
	var out strings.Builder
	out.Grow(len(raw))
	for i := 0; i < len(raw); i++ {
		out.WriteRune(character(raw[i]))
	}
	return out.String()
}

func decodeField(raw string, unicode bool, policy EncodingErrors) (string, error) {
	if !unicode {
		return decode437(raw), nil
	}
	if utf8.ValidString(raw) {
		return raw, nil
	}
	if policy == Replace {
		return strings.ToValidUTF8(raw, "\uFFFD"), nil
	}
	return "", ErrEncoding
}

// Encode strictly converts Go text for a record in this explicit encoding.
// It preserves control characters, including NUL.
func (e Encoding) Encode(text string) ([]byte, error) {
	switch e {
	case CP437:
		encoded, err := encode437(text, Strict)
		if err != nil {
			return nil, err
		}
		return []byte(encoded), nil
	case UTF8:
		if !utf8.ValidString(text) {
			return nil, ErrEncoding
		}
		return []byte(text), nil
	default:
		return nil, ErrInvalidParameter
	}
}

// Decode strictly converts a record from this explicit encoding to Go text.
func (e Encoding) Decode(data []byte) (string, error) {
	if e != CP437 && e != UTF8 {
		return "", ErrInvalidParameter
	}
	return decodeField(string(data), e == UTF8, Strict)
}
