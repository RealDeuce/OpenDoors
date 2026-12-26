package opendoors

import (
	"fmt"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// DropRecord preserves the original caller independently of session settings.
// Edits to these copies do not affect the saved launch data used by ConfigEx.
type DropRecord struct {
	Format                                                    DropFormat
	Encoding                                                  Encoding
	Path, Name, Alias, ID, Number, Node, Connection, Endpoint string
	NameBytes, AliasBytes                                     []byte
	record                                                    *native.Record
}

// DropIssue identifies why a launch record could not be selected or read.
type DropIssue int

const (
	DropMissing   DropIssue = native.DropMissing
	DropAmbiguous DropIssue = native.DropAmbiguous
	DropMismatch  DropIssue = native.DropMismatch
	DropInvalid   DropIssue = native.DropInvalid
	DropIO        DropIssue = native.DropIO
)

// DropError retains the native field diagnostic and unwraps to ErrInvalidParameter.
type DropError struct {
	Kind   DropIssue
	Detail string
}

func (e *DropError) Error() string { return fmt.Sprintf("%v: %s", ErrInvalidParameter, e.Detail) }
func (e *DropError) Unwrap() error { return ErrInvalidParameter }

// DropOptions controls inspection. The zero value requires a DOOR32 account.
type DropOptions struct {
	AllowBlankAccount bool // Preserve an empty DOOR32 account as an empty string.
	_                 struct{}
}

func (o DropOptions) mode(mode int) int {
	if o.AllowBlankAccount {
		mode |= native.DropAllowBlankAccount
	}
	return mode
}

// ReadDropFile parses a named format even if the filename is unconventional.
func ReadDropFile(path string, format DropFormat) (*DropRecord, error) {
	return DropOptions{}.Read(path, format)
}

// Read applies these options to ReadDropFile.
func (o DropOptions) Read(path string, format DropFormat) (*DropRecord, error) {
	return inspectDropFile(path, o.mode(native.DropRead), format)
}

// FindDropFile selects the first format with matches and requires a unique valid file.
func FindDropFile(directory string, order ...DropFormat) (*DropRecord, error) {
	return DropOptions{}.Find(directory, order...)
}

// Find applies these options to FindDropFile.
func (o DropOptions) Find(directory string, order ...DropFormat) (*DropRecord, error) {
	return inspectDropFile(directory, o.mode(native.DropSearch), order...)
}

// InspectDropFile validates one file or a unique match in a directory before startup.
// Pass DropNone to accept any recognized format. Set ConfigEx.Record to use it.
func InspectDropFile(path string, expected DropFormat) (*DropRecord, error) {
	return DropOptions{}.Detect(path, expected)
}

// Detect applies these options to InspectDropFile.
func (o DropOptions) Detect(path string, expected DropFormat) (*DropRecord, error) {
	return inspectDropFile(path, o.mode(native.DropDetect), expected)
}

func inspectDropFile(path string, mode int, formats ...DropFormat) (*DropRecord, error) {
	if err := validatePath(path); err != nil {
		return nil, err
	}
	order := make([]byte, len(formats))
	for i, f := range formats {
		order[i] = byte(f)
	}
	r, kind, why := native.Inspect(path, mode, order)
	if r == nil {
		return nil, &DropError{DropIssue(kind), why}
	}
	encoding := CP437
	if r.UTF8 {
		encoding = UTF8
	}
	name, err := encoding.Decode([]byte(r.Name))
	if err != nil {
		return nil, err
	}
	alias, err := encoding.Decode([]byte(r.Alias))
	if err != nil {
		return nil, err
	}
	endpoint, err := encoding.Decode([]byte(r.Endpoint))
	if err != nil {
		return nil, err
	}
	return &DropRecord{Format: DropFormat(r.Format), Encoding: encoding, Path: r.Path, Name: name, Alias: alias,
		ID: r.ID, Number: r.Number, Node: r.Node, Connection: r.Connection, Endpoint: endpoint,
		NameBytes: []byte(r.Name), AliasBytes: []byte(r.Alias), record: r}, nil
}

// DropSource holds independent copies of the saved fields. Optional fields
// are nil only when absent. Numeric fields retain the spelling in the file.
type DropSource struct {
	Format                                                                                         DropFormat
	Encoding                                                                                       Encoding
	Path, Name, Alias, ID, Number, Node, Connection, Endpoint                                      string
	Minutes, Seconds, Deadline, Baud, LockedBaud, Port, Security, Columns, Rows, BBSName, Location *string
	ANSI, Avatar, RIP, LocalDisplay                                                                *bool
}

// DropTransport names the original connection before overrides.
type DropTransport string

const (
	TransportUnknown   DropTransport = ""
	TransportLocal     DropTransport = "local"
	TransportStdio     DropTransport = "stdio"
	TransportSerial    DropTransport = "serial"
	TransportWinSerial DropTransport = "winserial"
	TransportSocket    DropTransport = "socket"
	TransportTelnet    DropTransport = "telnet"
	TransportHandle    DropTransport = "handle"
	TransportUART      DropTransport = "uart"
	TransportFOSSIL    DropTransport = "fossil"
)

// Transport reports the method declared in the file.
func (d *DropRecord) Transport() DropTransport {
	if d == nil || d.record == nil {
		return TransportUnknown
	}
	return DropTransport(d.record.Transport().Method)
}

// Handle returns an inherited handle, excluding port numbers and local placeholders.
func (d *DropRecord) Handle() (uintptr, bool) {
	if d == nil || d.record == nil {
		return 0, false
	}
	t := d.record.Transport()
	return t.Handle, t.HasHandle
}

// BaudRate reports a numeric connection rate, including an explicit zero.
func (d *DropRecord) BaudRate() (uint32, bool) {
	if d == nil || d.record == nil {
		return 0, false
	}
	t := d.record.Transport()
	return t.Baud, t.HasBaud
}

// Source reads the saved record independently of edits to the exported copies.
func (d *DropRecord) Source() (DropSource, error) {
	if d == nil || d.record == nil {
		return DropSource{}, ErrInvalidParameter
	}
	r := d.record
	s, ok := r.Source()
	if !ok {
		return DropSource{}, ErrInvalidParameter
	}
	enc := CP437
	if r.UTF8 {
		enc = UTF8
	}
	out := DropSource{Format: DropFormat(r.Format), Encoding: enc, Path: r.Path, Name: r.Name, Alias: r.Alias, ID: r.ID, Number: r.Number, Node: r.Node, Connection: r.Connection, Endpoint: r.Endpoint,
		Minutes:      s.Minutes,
		Seconds:      s.Seconds,
		Deadline:     s.Deadline,
		Baud:         s.Baud,
		LockedBaud:   s.LockedBaud,
		Port:         s.Port,
		Security:     s.Security,
		Columns:      s.Columns,
		Rows:         s.Rows,
		BBSName:      s.BBSName,
		Location:     s.Location,
		ANSI:         s.ANSI,
		Avatar:       s.Avatar,
		RIP:          s.RIP,
		LocalDisplay: s.LocalDisplay,
	}
	for _, p := range []*string{&out.Name, &out.Alias, &out.Endpoint, out.BBSName, out.Location} {
		if p != nil {
			text, err := enc.Decode([]byte(*p))
			if err != nil {
				return DropSource{}, err
			}
			*p = text
		}
	}
	return out, nil
}
