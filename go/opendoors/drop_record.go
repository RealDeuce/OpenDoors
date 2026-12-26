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

// InspectDropFile validates one file or a unique match in a directory before startup.
// Pass DropNone to accept any recognized format. Set ConfigEx.Record to use it.
func InspectDropFile(path string, expected DropFormat) (*DropRecord, error) {
	if err := validatePath(path); err != nil {
		return nil, err
	}
	r, why := native.Inspect(path, byte(expected))
	if r == nil {
		return nil, fmt.Errorf("%w: %s", ErrInvalidParameter, why)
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
	return &DropRecord{Format: DropFormat(r.Format), Encoding: encoding, Path: r.Path, Name: name, Alias: alias,
		ID: r.ID, Number: r.Number, Node: r.Node, Connection: r.Connection, Endpoint: r.Endpoint,
		NameBytes: []byte(r.Name), AliasBytes: []byte(r.Alias), record: r}, nil
}
