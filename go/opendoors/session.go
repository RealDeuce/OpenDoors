package opendoors

import (
	"math"
	"strings"
	"time"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// Elapsed reads the OpenDoors session clock used by absolute deadlines.
func (d *Door) Elapsed() (time.Duration, error) {
	s, err := d.enter()
	if err != nil {
		return 0, err
	}
	defer s.mu.Unlock()
	ms, code := native.Elapsed()
	return time.Duration(ms) * time.Millisecond, s.result("session time", code)
}

func absolute(end time.Duration) (native.Wait, error) {
	if end < 0 || end > (math.MaxUint32+1)*time.Second-time.Millisecond {
		return native.Wait{}, ErrInvalidParameter
	}
	return native.Until(uint64((end + time.Millisecond - 1) / time.Millisecond)), nil
}

// ReadEventUntil waits for a decoded event up to an absolute Elapsed value.
func (d *Door) ReadEventUntil(end time.Duration) (Event, bool, error) {
	wait, err := absolute(end)
	if err != nil {
		return Event{}, false, err
	}
	s, err := d.enter()
	if err != nil {
		return Event{}, false, err
	}
	defer s.mu.Unlock()
	return s.readUntil(wait)
}

// EightBit reports the caller's character framing independently of Telnet BINARY.
func (d *Door) EightBit() (bool, error) {
	s, err := d.enter()
	if err != nil {
		return false, err
	}
	defer s.mu.Unlock()
	b, c := native.EightBit()
	return b, s.result("eight-bit path", c)
}

// SetEightBit overrides the framing inferred from the drop file.
func (d *Door) SetEightBit(enabled bool) error {
	return d.command("eight-bit path", func() int { return native.SetEightBit(enabled) })
}

// LocalDisplayIsTTY reports whether the operator display uses a tty.
func (d *Door) LocalDisplayIsTTY() (bool, error) {
	s, err := d.enter()
	if err != nil {
		return false, err
	}
	defer s.mu.Unlock()
	b, c := native.TTY()
	return b, s.result("local display", c)
}

// SetDTR raises or lowers the modem signal. Lowering it on a socket closes the connection.
func (d *Door) SetDTR(high bool) error {
	return d.command("DTR", func() int { return native.DTR(high) })
}

// DetectTerminal probes missing ANSI and RIP capabilities. Probes discard queued input.
func (d *Door) DetectTerminal() (Terminal, error) {
	if err := d.prompt("terminal detection", native.Detect); err != nil {
		return Terminal{}, err
	}
	return d.Terminal()
}

// Chat enters operator chat until the sysop ends it.
func (d *Door) Chat() error { return d.prompt("chat", native.Chat) }

// SetPersonality selects a registered local console personality by name.
func (d *Door) SetPersonality(name string) error {
	if !printable(name) || len(name) > 32 {
		return ErrInvalidParameter
	}
	return d.command("personality", func() int { return native.Personality(name) })
}

// SetStatusLine selects the normal (0), alternate (1–7) or hidden (8) display.
func (d *Door) SetStatusLine(index int) error {
	if index < 0 || index > 8 {
		return ErrInvalidParameter
	}
	return d.command("status line", func() int { return native.StatusLine(index) })
}

// SplitCommandLine applies platform-specific OpenDoors tokenization, omitting argv[0].
func SplitCommandLine(text string) ([]string, error) {
	if strings.IndexByte(text, 0) >= 0 {
		return nil, ErrInvalidParameter
	}
	if err := process.lock(); err != nil {
		return nil, err
	}
	defer process.mu.Unlock()
	args, ok := native.Split(text)
	if !ok {
		return nil, ErrNative
	}
	return args, nil
}

// Program describes a trusted child. Args excludes argv[0], which defaults to
// Path. A nil Env inherits the environment. An empty slice clears it.
type Program struct {
	Path, Argv0 string
	Args, Env   []string
}

func (d *Door) launch(p Program, wait bool) (int, error) {
	if err := validatePath(p.Path); err != nil {
		return 0, err
	}
	if p.Argv0 == "" {
		p.Argv0 = p.Path
	}
	args := append([]string{p.Argv0}, p.Args...)
	for _, v := range args {
		if strings.IndexByte(v, 0) >= 0 {
			return 0, ErrInvalidParameter
		}
	}
	for _, v := range p.Env {
		if strings.IndexByte(v, '=') < 1 || strings.IndexByte(v, 0) >= 0 {
			return 0, ErrInvalidParameter
		}
	}
	var status int
	err := d.prompt("launch program", func() int {
		var code int
		status, code = native.Program(p.Path, args, p.Env, wait)
		return code
	})
	return status, err
}

// RunProgram waits and returns the 16-bit exit status. Nonzero exits are results.
func (d *Door) RunProgram(p Program) (int, error) { return d.launch(p, true) }

// StartProgram requests asynchronous launch. OpenDoors exposes no portable child handle.
func (d *Door) StartProgram(p Program) error {
	_, err := d.launch(p, false)
	return err
}

// RunCommand executes trusted platform command text. On Unix this invokes a shell.
func (d *Door) RunCommand(line string) error {
	if line == "" || strings.IndexByte(line, 0) >= 0 {
		return ErrInvalidParameter
	}
	return d.prompt("run command", func() int { return native.Command(line) })
}

// Reservation owns a queued or acquired request. Copies share its lifetime.
type Reservation struct {
	ticket *Door // A fresh handle identifies each request, including after cancellation.
}

// RequestReservation joins a named queue. Defer Close even after a timeout.
func (d *Door) RequestReservation(name string) (*Reservation, error) {
	if !printable(name) || len(name) > 31 {
		return nil, ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return nil, err
	}
	defer s.mu.Unlock()
	if s.ticket != nil {
		return nil, ErrBusy
	}
	if err = s.result("request reservation", native.Request(name)); err != nil {
		return nil, err
	}
	s.ticket = &Door{s}
	return &Reservation{s.ticket}, nil
}

// Wait returns false on timeout, keeping the request queued.
func (r *Reservation) Wait(timeout time.Duration) (bool, error) {
	ms, err := waitMillis(timeout)
	if err != nil {
		return false, err
	}
	return r.acquire(func() (native.Wait, int) { return native.Deadline(ms) })
}

// WaitUntil shares an absolute session deadline with other operations.
func (r *Reservation) WaitUntil(end time.Duration) (bool, error) {
	w, err := absolute(end)
	if err != nil {
		return false, err
	}
	return r.acquire(func() (native.Wait, int) { return w, 0 })
}

func (r *Reservation) acquire(deadline func() (native.Wait, int)) (bool, error) {
	if r == nil || r.ticket == nil {
		return false, ErrInvalidParameter
	}
	s, err := r.ticket.enter()
	if err != nil {
		return false, err
	}
	defer s.mu.Unlock()
	if s.ticket != r.ticket {
		return false, ErrInvalidParameter
	}
	wait, code := deadline()
	if err = s.result("session time", code); err != nil {
		return false, err
	}
	ok, code := native.Acquire(wait)
	if code != 0 {
		s.ticket = nil
	}
	return ok, s.result("wait for reservation", code)
}

// Close releases the resource or cancels a pending request.
func (r *Reservation) Close() error {
	if r == nil || r.ticket == nil {
		return ErrInvalidParameter
	}
	s, err := r.ticket.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	if s.ticket != r.ticket {
		return nil
	}
	s.ticket = nil
	return s.result("release reservation", native.Release())
}

// SetUnsolicitedOutput returns the previous setting. Re-enabling can dispatch
// deferred warnings or close the session.
func (d *Door) SetUnsolicitedOutput(enabled bool) (bool, error) {
	s, err := d.enter()
	if err != nil {
		return false, err
	}
	defer s.mu.Unlock()
	return s.unsolicited(enabled)
}

// OpenLog starts logging during a session. An empty path uses the configured name.
func (d *Door) OpenLog(path string) error {
	if path != "" {
		if err := validatePath(path); err != nil {
			return err
		}
	}
	if len(path) > 79 {
		return ErrInvalidParameter
	}
	s, err := d.enter()
	if err != nil {
		return err
	}
	defer s.mu.Unlock()
	if s.logging && path != "" {
		return ErrBusy
	}
	if path != "" {
		native.SetLogPath(path)
	}
	if err = s.result("open log", native.OpenLog()); err != nil {
		return err
	}
	s.logging = true
	return nil
}
