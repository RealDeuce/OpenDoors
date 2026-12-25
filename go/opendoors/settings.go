package opendoors

import (
	"fmt"
	"reflect"
	"runtime"
	"strings"
	"unicode/utf8"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// Bind the typed fields once. Offsets and storage sizes come from the SDK
// used to compile the private bridge, including on 32-bit Windows.
type member struct {
	group, index, element int
	name                  string
	field                 native.Field
}

var members = func() []member {
	var list []member
	t := reflect.TypeFor[Settings]()
	for g := range t.NumField() {
		group := t.Field(g).Type
		if group == reflect.TypeFor[WindowsSettings]() && runtime.GOOS != "windows" {
			continue
		}
		for i := range group.NumField() {
			f := group.Field(i)
			name := f.Tag.Get("od")
			field, ok := native.Lookup(name)
			if !ok {
				panic("missing control field " + name)
			}
			if f.Type.Kind() == reflect.Array {
				n := f.Type.Len()
				for j := range n {
					list = append(list, member{g, i, j, name, field.Element(j, n)})
				}
			} else {
				list = append(list, member{g, i, -1, name, field})
			}
		}
	}
	return list
}()

func (m member) value(v reflect.Value) reflect.Value {
	dst := v.Field(m.group).Field(m.index)
	if m.element >= 0 {
		return dst.Index(m.element)
	}
	return dst
}

func (format DropFormat) utf8Identity() bool {
	return format == DropBBSDev || format == DropDoorDrop
}

func (m member) encoding(unicode bool) Encoding {
	switch m.name {
	case "info_path", "od_config_filename", "od_logfile_name", "od_swapping_path":
		return DefaultEncoding
	case "user_handle", "user_name", "user_location", "system_name", "sysop_name":
		if unicode {
			return UTF8
		}
	}
	return CP437
}

func readSettings(policy EncodingErrors) (Settings, error) {
	var out Settings
	v := reflect.ValueOf(&out).Elem()
	format, _ := native.Lookup("od_info_type")
	unicode := DropFormat(format.Number()).utf8Identity()
	for _, m := range members {
		dst := m.value(v)
		switch dst.Kind() {
		case reflect.String:
			if m.name == "info_path" {
				path, ok := native.DropPath()
				if !ok {
					return Settings{}, ErrInvalidParameter
				}
				dst.SetString(path)
				continue
			}
			text := m.field.Text()
			if enc := m.encoding(unicode); enc != DefaultEncoding {
				var err error
				text, err = decodeField(text, enc == UTF8, policy)
				if err != nil {
					return Settings{}, fmt.Errorf("%s: %w", m.name, err)
				}
			}
			dst.SetString(text)
		case reflect.Bool:
			dst.SetBool(m.field.Number() != 0)
		case reflect.Int16, reflect.Int32:
			dst.SetInt(int64(m.field.Number()))
		default:
			dst.SetUint(m.field.Number())
		}
	}
	return out, nil
}

// Settings copies the live records. They can contain private BBS data.
func (d *Door) Settings() (Settings, error) {
	s, err := d.enter()
	if err != nil {
		return Settings{}, err
	}
	defer s.mu.Unlock()
	return readSettings(s.policy)
}

// UpdateSettings edits a detached copy and commits only changed fields after
// validation. Returning an error cancels the update. Door calls during edit
// return ErrBusy, including calls from other goroutines.
func (d *Door) UpdateSettings(edit func(*Settings) error) error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	return updateSettings(s.policy, false, edit)
}

// A native hook already has callback protection. During a plain Go edit
// (including BeforeInit), reject entry until the application returns.
func runSettingsEdit(edit func(*Settings) error, next *Settings) error {
	if !native.InCallback() {
		process.editing.Store(true)
		defer process.editing.Store(false)
	}
	return edit(next)
}

func updateSettings(policy EncodingErrors, startup bool, edit func(*Settings) error) error {
	if edit == nil {
		return ErrInvalidParameter
	}
	before, err := readSettings(policy)
	if err != nil {
		return err
	}
	next := before
	if err = runSettingsEdit(edit, &next); err != nil {
		return err
	}
	if before.State != next.State || next.Keys.HotKeyCount > 16 || next.Caller.MenuDepth > 50 && next.Caller.MenuDepth != before.Caller.MenuDepth {
		return ErrInvalidParameter
	}
	if runtime.GOOS != "windows" && next.Windows != before.Windows {
		return ErrUnsupported
	}
	if !startup {
		if before.Connection != next.Connection || before.Windows != next.Windows || before.Options.ForceLocal != next.Options.ForceLocal {
			return ErrInvalidParameter
		}
		if n := next.Caller.Minutes; n != before.Caller.Minutes && (n < 0 || int(n)+int(before.State.DeductedMinutes) >= 32767) {
			return ErrInvalidParameter
		}
	}
	o := next.Options
	if o.Paging != before.Options.Paging && o.Paging > PageDuringHours {
		return ErrInvalidParameter
	}
	if (o.Inactivity != before.Options.Inactivity || o.InactiveWarning != before.Options.InactiveWarning) && (o.Inactivity < 0 || o.InactiveWarning < 0 || o.InactiveWarning > o.Inactivity) {
		return ErrInvalidParameter
	}
	old, v := reflect.ValueOf(before), reflect.ValueOf(next)
	var apply []func()
	for _, m := range members {
		val := m.value(v)
		if val.Equal(m.value(old)) {
			continue
		}
		var number uint64
		switch val.Kind() {
		case reflect.String:
			text, err := m.encode(val.String(), next.Connection.InfoType.utf8Identity(), policy)
			if err != nil {
				return fmt.Errorf("%s: %w", m.name, err)
			}
			if m.name != "info_path" {
				apply = append(apply, func() { m.field.SetText(text) })
			}
			continue
		case reflect.Bool:
			if val.Bool() {
				number = 1
			}
		case reflect.Int16, reflect.Int32:
			number = uint64(val.Int())
		default:
			number = val.Uint()
		}
		apply = append(apply, func() { m.field.SetNumber(number) })
	}
	if next.Connection.DropFile != before.Connection.DropFile {
		if err := failure("drop file", native.SetDropPath(next.Connection.DropFile)); err != nil {
			return err
		}
	}
	for _, write := range apply {
		write()
	}
	return nil
}

func (m member) encode(text string, unicode bool, policy EncodingErrors) (string, error) {
	if strings.IndexByte(text, 0) >= 0 {
		return "", ErrInvalidParameter
	}
	switch m.encoding(unicode) {
	case CP437:
		var err error
		text, err = encode437(text, policy)
		if err != nil {
			return "", err
		}
	case UTF8:
		if !utf8.ValidString(text) {
			return "", ErrEncoding
		}
	default:
		if text != "" {
			if err := validatePath(text); err != nil {
				return "", err
			}
		}
	}
	if m.name != "info_path" && !m.field.Indirect && len(text) >= m.field.Width {
		return "", ErrInvalidParameter
	}
	// Only specific native prompts are printf templates. Restrict conversions to
	// the actual argument list and bound the kernel's 80-byte warning buffer.
	var conversions []string
	switch m.name {
	case "od_time_warning", "od_time_left":
		conversions = []string{"d"}
	case "od_status_line":
		if m.element == 1 {
			conversions = []string{"s", "s", "lu"}
		}
	case "od_logfile_messages":
		switch m.element {
		case 5:
			conversions = []string{"d"}
		case 11, 12:
			conversions = []string{"s"}
		}
	}
	if conversions != nil {
		width, ok := templateWidth(text, conversions)
		if !ok || m.name == "od_time_warning" && width >= 80 {
			return "", ErrInvalidParameter
		}
	}
	return text, nil
}

func templateWidth(s string, args []string) (int, bool) {
	total := 0
	for len(s) > 0 {
		if s[0] != '%' {
			total++
			s = s[1:]
			continue
		}
		s = s[1:]
		if strings.HasPrefix(s, "%") {
			total++
			s = s[1:]
			continue
		}
		if len(args) == 0 {
			return 0, false
		}
		s = strings.TrimLeft(s, "-+ 0")
		width := 0
		for len(s) > 0 && s[0] >= '0' && s[0] <= '9' {
			width = width*10 + int(s[0]-'0')
			if width > 1024 {
				return 0, false
			}
			s = s[1:]
		}
		if !strings.HasPrefix(s, args[0]) {
			return 0, false
		}
		total += max(width, 11)
		s = s[len(args[0]):]
		args = args[1:]
	}
	return total, true
}
