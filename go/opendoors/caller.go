package opendoors

import (
	"strings"
	"time"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// UserID is a comparable, opaque BBS identity. The zero value means absent.
type UserID struct{ key string }

// Valid reports whether OpenDoors obtained a nonempty identity for the caller.
func (id UserID) Valid() bool { return id.key != "" }

// Bytes returns a copy of the original opaque key.
func (id UserID) Bytes() []byte { return []byte(id.key) }

// User is an owned snapshot of the caller.
type User struct {
	ID                    UserID
	Name, Alias, Location string
	Security              uint16
	rawName               string
}

// DisplayName prefers the caller's alias and falls back to their name.
func (u User) DisplayName() string {
	if u.Alias != "" {
		return u.Alias
	}
	return u.Name
}

// NameBytes returns the current encoded name after case conversion and any edits.
func (u User) NameBytes() []byte { return []byte(u.rawName) }

// User copies the current identity, including any transient native key.
func (d *Door) User() (User, error) {
	s, err := d.enter()
	if err != nil {
		return User{}, err
	}
	defer s.mu.Unlock()
	raw, code := native.GetUser()
	if err := s.result("user", code); err != nil {
		return User{}, err
	}
	u := User{ID: UserID{raw.ID}, Security: raw.Security, rawName: raw.Name}
	u.Name, err = decodeField(raw.Name, raw.UTF8, s.policy)
	if err != nil {
		return User{}, err
	}
	u.Alias, err = decodeField(raw.Alias, raw.UTF8, s.policy)
	if err != nil {
		return User{}, err
	}
	u.Location, err = decodeField(raw.Location, raw.UTF8, s.policy)
	if err != nil {
		return User{}, err
	}
	return u, nil
}

// System records the BBS and node serving the caller.
type System struct {
	Name, Sysop string
	Node        uint16
}

// System copies the current BBS information.
func (d *Door) System() (System, error) {
	s, err := d.enter()
	if err != nil {
		return System{}, err
	}
	defer s.mu.Unlock()
	name, sysop, node, unicode := native.System()
	name, err = decodeField(name, unicode, s.policy)
	if err != nil {
		return System{}, err
	}
	sysop, err = decodeField(sysop, unicode, s.policy)
	if err != nil {
		return System{}, err
	}
	return System{Name: name, Sysop: sysop, Node: node}, nil
}

// Terminal reports advertised capabilities. An active window may be smaller.
type Terminal struct {
	Columns, Rows int
	ANSI          bool
	RIP           int
	Encoding      Encoding
}

// Fits reports whether a positive rectangle fits the configured viewport.
func (t Terminal) Fits(columns, rows int) bool {
	return columns > 0 && rows > 0 && columns <= t.Columns && rows <= t.Rows
}

// SizeSource describes where one dimension came from.
type SizeSource uint8

const (
	SizeAssumed SizeSource = iota
	SizeSupplied
	SizeDetected
)

// Geometry separates the terminal size estimate from the active page length.
type Geometry struct {
	Columns, Rows, PageLength           int
	ColumnSource, RowSource, PageSource SizeSource
}

// APIRevision identifies the cumulative native interface used by this binding.
const APIRevision = native.APIRevision

// Fits checks a positive rectangle against the terminal, independent of paging.
func (g Geometry) Fits(columns, rows int) bool {
	return columns > 0 && rows > 0 && columns <= g.Columns && rows <= g.Rows
}

// PhysicalSize measures the local output independently of caller geometry.
// The third result is false when no physical size is available.
func (d *Door) PhysicalSize() (columns, rows int, ok bool, err error) {
	s, err := d.enter()
	if err != nil {
		return 0, 0, false, err
	}
	defer s.mu.Unlock()
	columns, rows, ok = native.PhysicalSize()
	return columns, rows, ok, nil
}

// ScreenGeneration reports separate local and remote invalidation counters.
// Compare for inequality against a snapshot taken after the last repaint.
func (d *Door) ScreenGeneration() (local, remote uint32, err error) {
	s, err := d.enter()
	if err != nil {
		return 0, 0, err
	}
	defer s.mu.Unlock()
	local, remote = native.ScreenGeneration()
	return local, remote, nil
}

// Geometry checks the current local size when an axis was left unspecified.
func (d *Door) Geometry() (Geometry, error) {
	s, err := d.enter()
	if err != nil {
		return Geometry{}, err
	}
	defer s.mu.Unlock()
	c, r, page, x, y, p, code := native.Geometry()
	return Geometry{c, r, page, SizeSource(x), SizeSource(y), SizeSource(p)}, s.result("geometry", code)
}

// Terminal copies the current capabilities and transport encoding.
func (d *Door) Terminal() (Terminal, error) {
	s, err := d.enter()
	if err != nil {
		return Terminal{}, err
	}
	defer s.mu.Unlock()
	cols, rows, ansi, rip, unicode := native.Terminal()
	encoding := CP437
	if unicode {
		encoding = UTF8
	}
	return Terminal{Columns: cols, Rows: rows, ANSI: ansi, RIP: rip, Encoding: encoding}, nil
}

// Connection describes the result of the most recent carrier check.
type Connection uint8

const (
	Local Connection = iota
	Connected
	Disconnected
)

// Connection checks carrier for a remote caller. V6 may initiate shutdown.
func (d *Door) Connection() (Connection, error) {
	s, err := d.enter()
	if err != nil {
		return 0, err
	}
	defer s.mu.Unlock()
	return s.connection()
}

func (s *session) connection() (Connection, error) {
	local, carrier, code := native.Connection()
	if err := s.result("carrier", code); err != nil {
		return 0, err
	}
	switch {
	case local:
		return Local, nil
	case carrier:
		return Connected, nil
	default:
		return Disconnected, nil
	}
}

// TimeRemaining distinguishes a finite duration from the saturated V6
// counter. AtMaximum may mean unlimited or a distant deadline.
type TimeRemaining struct {
	Duration  time.Duration
	AtMaximum bool
}

// TimeRemaining reads the current session balance in whole minutes.
// Check AtMaximum before interpreting a zero Duration as expired time.
func (d *Door) TimeRemaining() (TimeRemaining, error) {
	s, err := d.enter()
	if err != nil {
		return TimeRemaining{}, err
	}
	defer s.mu.Unlock()
	n := native.Minutes()
	if n == 32767 {
		return TimeRemaining{AtMaximum: true}, nil
	}
	return TimeRemaining{Duration: time.Duration(max(n, 0)) * time.Minute}, nil
}

// SetTimeRemaining changes the live balance in whole minutes. Writing a
// legacy drop file can add back the startup deduction at shutdown.
func (d *Door) SetTimeRemaining(t time.Duration) error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	if t < 0 || t >= 32767*time.Minute || t%time.Minute != 0 {
		return ErrInvalidParameter
	}
	return s.result("set time remaining", native.SetMinutes(int(t/time.Minute)))
}

// Inactivity returns the live warning and idle timeout.
func (d *Door) Inactivity() (Inactivity, error) {
	s, err := d.enter()
	if err != nil {
		return Inactivity{}, err
	}
	defer s.mu.Unlock()
	w, t := native.Inactivity()
	return Inactivity{Warning: time.Duration(max(w, 0)) * time.Second, Timeout: time.Duration(max(t, 0)) * time.Second}, nil
}

// SetDoorTimeLimit starts a new allowance from now without changing the BBS
// balance. Zero clears the limit. A nonzero warning requests one notification
// when at most that much time remains. Both durations must be whole seconds
// in the range 0 through 4294967295.
func (d *Door) SetDoorTimeLimit(limit, warning time.Duration) error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	for _, duration := range []time.Duration{limit, warning} {
		if duration < 0 || duration%time.Second != 0 || duration >= 1<<32*time.Second {
			return ErrInvalidParameter
		}
	}
	return s.result("door time limit", native.SetDoorTimeLimit(uint32(limit/time.Second), uint32(warning/time.Second)))
}

// TimeSource identifies the limiting clock.
type TimeSource uint8

const (
	TimeUnlimited TimeSource = native.TimeUnlimited
	TimeBBS       TimeSource = native.TimeBBS
	TimeStartup   TimeSource = native.TimeStartup
	TimeHost      TimeSource = native.TimeHost
	TimeDoor      TimeSource = native.TimeDoor
)

// TimeBudget reports remaining whole seconds, rounded up. Check Source
// for TimeUnlimited before treating zero as expiration.
type TimeBudget struct {
	Remaining time.Duration
	Source    TimeSource
}

// LaunchInfo reports the active format, locality and original account fields.
// Empty strings mean absent. SourceID does not replace the existing User.ID save key.
type LaunchInfo struct {
	Format                 DropFormat
	Local                  bool
	SourceID, SourceNumber string
	HasSourceKey           bool
}

// LaunchInfo reads only the launch classification and source identity.
func (d *Door) LaunchInfo() (LaunchInfo, error) {
	s, err := d.enter()
	if err != nil {
		return LaunchInfo{}, err
	}
	defer s.mu.Unlock()
	format, local, id, number, keyed := native.LaunchInfo()
	if format < 0 {
		return LaunchInfo{}, ErrNative
	}
	return LaunchInfo{DropFormat(format), local, id, number, keyed}, nil
}

// SampleTime returns the effective budget and the elapsed session time used to compute it.
func (d *Door) SampleTime() (TimeBudget, time.Duration, error) {
	s, err := d.enter()
	if err != nil {
		return TimeBudget{}, 0, err
	}
	defer s.mu.Unlock()
	source, seconds, at, ms, code := native.SampleTime()
	if err = s.result("sample time", code); err != nil {
		return TimeBudget{}, 0, err
	}
	return TimeBudget{time.Duration(seconds) * time.Second, TimeSource(source)}, time.Duration(at)*time.Second + time.Duration(ms)*time.Millisecond, nil
}

// EffectiveTime compares the minute balance and active deadlines without polling.
func (d *Door) EffectiveTime() (TimeBudget, error) {
	s, err := d.enter()
	if err != nil {
		return TimeBudget{}, err
	}
	defer s.mu.Unlock()
	source, seconds, code := native.EffectiveTime()
	if err = s.result("effective time", code); err != nil {
		return TimeBudget{}, err
	}
	return TimeBudget{time.Duration(seconds) * time.Second, TimeSource(source)}, nil
}

// SetDoorDeadline uses the same clock as Elapsed. An elapsed deadline expires
// immediately, including zero. Warning is a whole number of seconds.
func (d *Door) SetDoorDeadline(deadline, warning time.Duration) error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	end, err := absolute(deadline)
	if err != nil || warning < 0 || warning%time.Second != 0 || warning >= 1<<32*time.Second {
		return ErrInvalidParameter
	}
	return s.result("door deadline", native.SetDoorDeadline(end, uint32(warning/time.Second)))
}

// ClearDoorDeadline removes either form of runtime limit.
func (d *Door) ClearDoorDeadline() error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	return s.result("clear deadline", native.ClearDoorDeadline())
}

// SetDoorMessages copies literal warning and expiry text. Nil restores the
// default for that message. Each message must fit in 255 CP437 bytes.
func (d *Door) SetDoorMessages(warning, expiry *string) error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	var encoded [2]*string
	for i, text := range []*string{warning, expiry} {
		if text == nil {
			continue
		}
		value, err := encode437(*text, Strict)
		if err != nil {
			return err
		}
		if len(value) > 255 || strings.IndexByte(value, 0) >= 0 {
			return ErrInvalidParameter
		}
		encoded[i] = &value
	}
	return s.result("door messages", native.SetDoorMessages(encoded[0], encoded[1]))
}

// SetInactivity applies a new policy to subsequent idle processing.
func (d *Door) SetInactivity(i Inactivity) error {
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	if err := i.validate(); err != nil {
		return err
	}
	native.SetInactivity(int(i.Warning/time.Second), int(i.Timeout/time.Second))
	return nil
}
