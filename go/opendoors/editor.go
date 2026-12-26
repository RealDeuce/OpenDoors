package opendoors

import (
	"math"
	"strings"
	"time"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// InputMode selects how terminal bytes become keyboard events.
type InputMode uint8

const (
	PreserveControls      InputMode = iota // Translate escape sequences only.
	TranslateControls                      // Also translate control-key shortcuts.
	RawInput                               // Preserve remote bytes, including terminal sequences.
	CP437Input                             // Translate controls and skip characters outside CP437.
	CP437PreserveControls                  // As CP437Input, preserving control bytes.
)

// Input is a wire byte, a CP437 byte or an extended scan code.
type Input struct {
	Source   InputSource
	Byte     byte
	Extended bool
}

// ReadInput reads one byte or extended key. CP437 modes skip malformed
// and unmapped characters. Other modes return wire bytes, including saved
// UTF-8 prefixes. Use ReadEvent for decoded text.
func (d *Door) ReadInput(mode InputMode, timeout time.Duration) (Input, bool, error) {
	ms, err := waitMillis(timeout)
	if err != nil || mode > CP437PreserveControls {
		return Input{}, false, ErrInvalidParameter
	}
	return d.input(mode, func() (native.Wait, int) { return native.Deadline(ms) })
}

// ReadInputUntil reads a single sample before an absolute session deadline.
func (d *Door) ReadInputUntil(mode InputMode, end time.Duration) (Input, bool, error) {
	w, err := absolute(end)
	if err != nil || mode > CP437PreserveControls {
		return Input{}, false, ErrInvalidParameter
	}
	return d.input(mode, func() (native.Wait, int) { return w, 0 })
}

func (d *Door) input(mode InputMode, deadline func() (native.Wait, int)) (Input, bool, error) {
	s, err := d.enter()
	if err != nil {
		return Input{}, false, err
	}
	defer s.mu.Unlock()
	wait, code := deadline()
	if err = s.result("session time", code); err != nil {
		return Input{}, false, err
	}
	mapped := mode == CP437Input || mode == CP437PreserveControls
	if !mapped && s.decoder.replay != nil {
		return Input{}, false, ErrUnsupported
	}
	if s.pendingCharacter() {
		expired, code := wait.Expired()
		if err := s.result("session time", code); err != nil || expired {
			return Input{}, false, err
		}
	}
	_, _, _, _, utf := native.Terminal()
	local := native.Local()
	if mode == CP437Input {
		mode = TranslateControls
	} else if mode == CP437PreserveControls {
		mode = PreserveControls
	}
	for polls := 0; ; polls++ {
		if mapped && wait == (native.Wait{}) && polls == 64 {
			return Input{}, false, nil
		}
		var sample native.Sample
		switch {
		case s.decoder.replay != nil:
			sample = *s.decoder.replay
			s.decoder.replay = nil
			native.SetInputPending(false)
		case len(s.decoder.prefix) > 0 && !mapped:
			sample = s.decoder.takeByte()
		case s.decoder.orphaned():
			s.decoder.takeByte()
			continue
		default:
			next, ok, code := native.InputMode(wait, int(mode))
			if err = s.result("input", code); err != nil || !ok {
				return Input{}, false, err
			}
			sample = next
		}
		in := Input{Byte: sample.Byte, Extended: sample.Extended}
		if sample.Remote && !local {
			in.Source = RemoteInput
		}
		s.decoder.afterCR[in.Source] = false
		if mapped && utf && sample.Remote {
			ev, ready, _ := s.decoder.accept(sample, true, local, Replace)
			if s.decoder.replay != nil {
				native.SetInputPending(true)
			}
			if !ready {
				continue
			}
			if ev.Key.Code == KeyRune {
				b, ok := cp437Byte(ev.Key.Rune)
				if !ok {
					continue
				}
				in.Byte = b
			}
		}
		return in, true, nil
	}
}

// prompt serializes native input consumers with the Go decoder.
func (d *Door) prompt(op string, run func() int) error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	if s.pendingCharacter() {
		return ErrUnsupported
	}
	if err = s.result("flush", native.Flush()); err != nil {
		return err
	}
	clear(s.decoder.afterCR[:])
	return s.result(op, run())
}

// SendFileSection displays the section starting at @#name in a trusted file.
func (d *Door) SendFileSection(path, name string) error {
	if err := validatePath(path); err != nil {
		return err
	}
	if name == "" || strings.ContainsAny(name, "\x00\r\n") {
		return ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	section, err := s.encoded(name)
	if err != nil {
		return err
	}
	if len(section) > 253 {
		return ErrInvalidParameter
	}
	return s.result("display section", native.Section(path, section))
}

// ListFiles displays a FILES.BBS index. An empty path uses the current directory.
func (d *Door) ListFiles(path string) error {
	if path != "" {
		if err := validatePath(path); err != nil {
			return err
		}
	}
	if len(path) > 99 {
		return ErrInvalidParameter
	}
	return d.prompt("list files", func() int { return native.ListFiles(path) })
}

// ShowMenu displays a hotkey file without waiting for a choice after display.
func (d *Door) ShowMenu(path, choices string) (rune, bool, error) {
	return d.HotkeyMenu(path, choices, false)
}

// HotkeyMenu accepts CP437 choices including Enter (\r). When wait is false
// only keys pressed during display are considered.
func (d *Door) HotkeyMenu(path, choices string, wait bool) (rune, bool, error) {
	if err := validatePath(path); err != nil {
		return 0, false, err
	}
	if choices == "" || strings.IndexByte(choices, 0) >= 0 {
		return 0, false, ErrInvalidParameter
	}
	keys, err := encode437(choices, Strict)
	if err != nil {
		return 0, false, err
	}
	var b byte
	err = d.prompt("show menu", func() int {
		var code int
		b, code = native.Menu(path, keys, wait)
		return code
	})
	return character(b), b != 0, err
}

// PopupMenu holds up to 21 labels. Prefix a hotkey with ^. Keep retains the
// highlighted selection at Level (0–10) until ClosePopup or cancellation.
type PopupMenu struct {
	Title                       string
	Items                       []string
	Left, Top, Level            int
	AllowCancel, PullDown, Keep bool
}

const (
	PopupCancel = -1
	PopupLeft   = -2
	PopupRight  = -3
)

// Popup returns a zero-based choice or PopupCancel, PopupLeft or PopupRight.
// To resume a retained menu, supply just its level.
func (d *Door) Popup(menu PopupMenu) (int, error) {
	s, err := d.enter()
	if err != nil {
		return 0, err
	}
	defer s.mu.Unlock()
	if s.pendingCharacter() {
		return 0, ErrUnsupported
	}
	return s.popup(menu)
}

// EditorMenu permits a nested, temporary popup while the editor is suspended.
type EditorMenu struct{ scope *menuScope }
type menuScope struct{ s *session }

// Popup draws a temporary menu during OnMenu. It must close before editing resumes.
func (m *EditorMenu) Popup(menu PopupMenu) (int, error) {
	if m == nil || m.scope == nil || m.scope.s == nil {
		return 0, ErrSessionEnded
	}
	if menu.Keep || len(menu.Items) == 0 {
		return 0, ErrInvalidParameter
	}
	return m.scope.s.popup(menu)
}

func (s *session) popup(menu PopupMenu) (int, error) {
	if menu.Level < 0 || menu.Level >= len(s.popups) || !position(menu.Top, menu.Left) || menu.Top >= 25 || menu.Left >= 80 || len(menu.Items) > 21 {
		return 0, ErrInvalidParameter
	}
	retained := s.popups[menu.Level]
	if retained != (len(menu.Items) == 0) {
		return 0, ErrInvalidParameter
	}
	title, err := s.encoded(menu.Title)
	if err != nil {
		return 0, err
	}
	labels := make([]string, len(menu.Items))
	for i, item := range menu.Items {
		if item == "" || strings.Contains(item, "|") || strings.HasSuffix(item, "^") {
			return 0, ErrInvalidParameter
		}
		label, err := s.encoded(item)
		if err != nil {
			return 0, err
		}
		if len(label)-strings.Count(label, "^") > 76 {
			return 0, ErrInvalidParameter
		}
		labels[i] = label
	}
	if err = s.result("flush", native.Flush()); err != nil {
		return 0, err
	}
	clear(s.decoder.afterCR[:])
	result, code := native.Popup(title, strings.Join(labels, "|"), menu.Left, menu.Top, menu.Level, menu.AllowCancel, menu.PullDown, menu.Keep, false)
	if err = s.result("popup", code); err != nil {
		return 0, err
	}
	s.popups[menu.Level] = (retained || menu.Keep) && result > 0
	if result >= 0 {
		result--
	}
	return result, nil
}

// ClosePopup restores the cells beneath a retained menu.
func (d *Door) ClosePopup(level int) error {
	if level < 0 || level > 10 {
		return ErrInvalidParameter
	}
	return d.command("close popup", func() int { return d.state.closePopup(level) })
}

func (s *session) closePopup(level int) int {
	if !s.popups[level] {
		return 0
	}
	_, code := native.Popup("", "", 0, 0, level, false, false, false, true)
	if code == 0 {
		s.popups[level] = false
	}
	return code
}

// ReadLineRange echoes a line accepting only CP437 bytes in [low, high].
func (d *Door) ReadLineRange(capacity int, low, high byte) (string, error) {
	if capacity < 1 || capacity > 65534 || low > high {
		return "", ErrInvalidParameter
	}
	var text string
	err := d.prompt("read line", func() int {
		var c int
		text, c = native.Line(capacity, low, high)
		return c
	})
	return decode437(text), err
}

// FieldOptions combines formatted editor behaviors.
type FieldOptions uint16

const (
	NoRedraw FieldOptions = 1 << iota
	FieldMode
	EditExisting
	StrictInput
	Password
	AllowCancel
	FillString
	AutoEnter
	AutoDelete
	KeepBlank
	PermanentLiterals
	LeaveBlank
	ShowSize
	CP437Field   // Accept CP437 Latin letters and high bytes in printable positions.
	Unrestricted // Accept bytes 0x20 through 0xff unchanged in all editable positions.
)

// Field describes a CP437 input mask at a zero-based position.
type Field struct {
	Format, Value     string
	Row, Column       int
	Normal, Highlight byte
	Blank             rune
	Options           FieldOptions
}

// EditAction tells a form which field to visit next.
type EditAction uint8

const (
	EditCancel EditAction = iota + 1
	EditAccept
	EditPrevious
	EditNext
)

// EditField edits at most 80 positions. A nonempty Value enables EditExisting.
func (d *Door) EditField(f Field) (string, EditAction, error) {
	if !position(f.Row, f.Column) || f.Format == "" || f.Options >= Unrestricted<<1 {
		return "", 0, ErrInvalidParameter
	}
	if f.Blank == 0 {
		f.Blank = ' '
	}
	if f.Value != "" {
		f.Options |= EditExisting
	}
	if strings.IndexByte(f.Format+f.Value, 0) >= 0 {
		return "", 0, ErrInvalidParameter
	}
	format, err := encode437(f.Format, Strict)
	if err != nil {
		return "", 0, err
	}
	initial, err := encode437(f.Value, Strict)
	if err != nil {
		return "", 0, err
	}
	blank, err := encode437(string(f.Blank), Strict)
	if err != nil {
		return "", 0, err
	}
	var text string
	var action int
	err = d.prompt("edit field", func() int {
		var code int
		text, action, code = native.EditField(initial, format, f.Row, f.Column, f.Normal, f.Highlight, blank[0], uint16(f.Options))
		return code
	})
	return decode437(text), EditAction(action), err
}

// TextFormat selects the editor's line break and wrapping rules.
type TextFormat uint8

const (
	ParagraphBreaks TextFormat = iota // Wrap for display and save only paragraph breaks.
	LineBreaks                        // Store line breaks as new text wraps.
	FTSCMessage                       // Use CR for paragraphs and hide FTSC control lines.
	NoWordWrap                        // Keep explicit breaks and disable word wrap.
)

// TextEditor configures [Door.EditText]. Its zero value edits paragraphs
// in an 80-column, 23-row area with a fixed buffer.
type TextEditor struct {
	Capacity int        // Initial CP437 bytes excluding the terminator. Zero uses max(4096, encoded length).
	Grow     bool       // Allow allocation beyond Capacity.
	Area     *Rect      // Inclusive bounds, at least two rows and columns. Nil uses the default area.
	Format   TextFormat // Defaults to ParagraphBreaks.

	// OnMenu handles Escape and Ctrl-Z. Return true to finish, false to
	// resume or an error to stop. A nil callback finishes on either key.
	// Use [EditorMenu.Popup] during the callback. Do not reenter the Door.
	OnMenu func(*EditorMenu) (bool, error)
}

// EditText edits a multiline message on an ANSI or AVATAR terminal.
// Pass an empty initial string for a new message. The initial text must
// be representable in CP437, even in a UTF-8 session.
//
// A successful return includes all edits, including those made before
// Escape or Ctrl-Z. To offer a discard command, record that choice in
// OnMenu and keep the original string when EditText returns.
func (d *Door) EditText(initial string, o TextEditor) (string, error) {
	return d.editText(initial, o, false)
}

// EditTextCP437 works like EditText and accepts all high bytes as text.
func (d *Door) EditTextCP437(initial string, o TextEditor) (string, error) {
	return d.editText(initial, o, true)
}

func (d *Door) editText(initial string, o TextEditor, cp437 bool) (string, error) {
	if o.Format > NoWordWrap || o.Capacity < 0 || strings.IndexByte(initial, 0) >= 0 {
		return "", ErrInvalidParameter
	}
	text, err := encode437(initial, Strict)
	if err != nil {
		return "", err
	}
	if o.Capacity == 0 {
		o.Capacity = max(4096, len(text))
	}
	if len(text) > o.Capacity || o.Capacity >= math.MaxInt32 {
		return "", ErrInvalidParameter
	}
	var l, t, r, b int
	if a := o.Area; a != nil {
		if !a.valid() || a.Left == a.Right || a.Top == a.Bottom {
			return "", ErrInvalidParameter
		}
		l, t, r, b = a.Left+1, a.Top+1, a.Right+1, a.Bottom+1
	}
	var menuErr error
	var callback func() bool
	if o.OnMenu != nil {
		callback = func() bool {
			scope := &menuScope{d.state}
			defer func() { scope.s = nil }()
			var done bool
			done, menuErr = o.OnMenu(&EditorMenu{scope})
			return done || menuErr != nil || d.state.ended
		}
	}
	err = d.prompt("edit text", func() int {
		var code int
		text, code = native.Edit(text, o.Capacity+1, l, t, r, b, int(o.Format), o.Grow, cp437, callback)
		return code
	})
	if err == nil {
		err = menuErr
	}
	return decode437(text), err
}

// ReadKeyByte waits for the next byte using the native LF filter.
func (d *Door) ReadKeyByte() (byte, error) {
	var b byte
	err := d.prompt("key", func() int {
		var c int
		b, c = native.KeyByte(true)
		return c
	})
	return b, err
}

// PollByte checks the same queue. Native zero is indistinguishable from no input.
func (d *Door) PollByte() (byte, bool, error) {
	var b byte
	err := d.prompt("poll byte", func() int {
		var c int
		b, c = native.KeyByte(false)
		return c
	})
	return b, b != 0, err
}

// Choose waits for a CP437 answer, including nonprinting choices such as Enter.
// Include at least one choice other than LF, which the key reader discards.
func (d *Door) Choose(choices string) (rune, error) {
	if strings.Trim(choices, "\n") == "" || strings.IndexByte(choices, 0) >= 0 {
		return 0, ErrInvalidParameter
	}
	text, err := encode437(choices, Strict)
	if err != nil {
		return 0, err
	}
	var b byte
	err = d.prompt("answer", func() int {
		var c int
		b, c = native.Choose(text)
		return c
	})
	return character(b), err
}
