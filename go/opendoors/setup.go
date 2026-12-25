package opendoors

import (
	"runtime"
	"strings"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors/internal/native"
)

// Setup selects optional native launcher services. Arguments omits argv[0].
// Native help, malformed options and fatal configuration errors may exit the process.
// BeforeInit runs after Config defaults and before native arguments and drop files.
// Some fields, including most prompts, get new defaults during initialization.
type Setup struct {
	Arguments             []string
	GUICommandLine        *string // Windows GUI subsystem only, excludes the executable.
	ConfigFile            string
	UseDefaultConfig      bool
	EnableLog             bool
	Port                  *byte
	EightBit              *bool
	BeforeInit            func(*Settings) error
	Hooks                 Hooks
	HotKeys               []HotKey
	DefaultPersonality    BuiltinPersonality
	DefaultDraw           PersonalityFunc // Custom fallback in place of DefaultPersonality.
	MultiplePersonalities bool
	Personalities         []Personality
}

// Hooks run synchronously inside native operations. Do not call Door methods
// from a hook. Help and Configure can run on the Windows UI thread.
// Returning false from BeforeChat cancels chat. Returning true from MissingFile
// enables local mode. Flag returns true to consume an option without a value.
type Hooks struct {
	BeforeExit, AfterChat, BeforeShell, AfterShell, Kernel func(*HookContext)
	Help, Configure, Usage                                 func()
	BeforeChat, MissingFile                                func(*HookContext) bool
	LocalInput                                             func(*HookContext, uint16)
	TimeMessage                                            func(*HookContext, string)
	ConfigLine, Argument                                   func(ctx *HookContext, key, value string)
	Flag                                                   func(ctx *HookContext, key string) bool
}

// HookContext grants access to session records during a synchronous hook.
// All copies expire when the hook returns.
type HookContext struct{ scope *hookScope }
type hookScope struct {
	active, startup bool
	policy          EncodingErrors
}

func withHook(policy EncodingErrors, startup bool, fn func(*HookContext)) {
	scope := &hookScope{active: true, startup: startup, policy: policy}
	defer func() { scope.active = false }()
	fn(&HookContext{scope})
}

func bindHook(policy EncodingErrors, fn func(*HookContext)) func() {
	if fn == nil {
		return nil
	}
	return func() { withHook(policy, false, fn) }
}

// Settings takes a snapshot without reentering the kernel.
func (c *HookContext) Settings() (Settings, error) {
	if c == nil || c.scope == nil || !c.scope.active {
		return Settings{}, ErrSessionEnded
	}
	return readSettings(c.scope.policy)
}

// UpdateSettings commits validated changes while native processing is suspended.
func (c *HookContext) UpdateSettings(edit func(*Settings) error) error {
	if c == nil || c.scope == nil || !c.scope.active {
		return ErrSessionEnded
	}
	return updateSettings(c.scope.policy, c.scope.startup, edit)
}

// HotKey associates a local operator key code with an action.
type HotKey struct {
	Key uint16
	Run func(*HookContext)
}

// BuiltinPersonality selects a native operator status display.
type BuiltinPersonality byte

const (
	Standard BuiltinPersonality = iota + 1
	OneRow
	PCBoard
	RemoteAccess
	Wildcat
)

// PersonalityFunc handles one operation on the local console.
type PersonalityFunc func(*Console, PersonalityOperation)

// Personality receives status display operations on a supported console.
// Top and Bottom delimit the zero-based inclusive output rows.
type Personality struct {
	Name        string
	Top, Bottom byte
	Draw        PersonalityFunc
}

// PersonalityOperation identifies a display (0–7), update (10–17) or lifecycle call.
type PersonalityOperation byte

const (
	DisplayStatus         PersonalityOperation = 0
	UpdateStatus          PersonalityOperation = 10
	InitializePersonality PersonalityOperation = 20
	PersonalityHotKey     PersonalityOperation = 21
	FinalizePersonality   PersonalityOperation = 22
)

// Validate checks launcher options without reading files or invoking callbacks.
func (o Setup) Validate() error {
	if line := o.GUICommandLine; line != nil {
		if o.Arguments != nil || strings.IndexByte(*line, 0) >= 0 {
			return ErrInvalidParameter
		}
		if runtime.GOOS != "windows" {
			return ErrUnsupported
		}
	}
	if o.DefaultDraw != nil && o.DefaultPersonality != 0 {
		return ErrInvalidParameter
	}
	if len(o.HotKeys) > 16 || len(o.Personalities) > 7 || o.DefaultPersonality > Wildcat {
		return ErrInvalidParameter
	}
	if o.ConfigFile != "" {
		if err := validatePath(o.ConfigFile); err != nil {
			return err
		}
	}
	for _, arg := range o.Arguments {
		if strings.IndexByte(arg, 0) >= 0 {
			return ErrInvalidParameter
		}
	}
	seen := map[uint16]bool{}
	for _, key := range o.HotKeys {
		if key.Key == 0 || key.Run == nil || seen[key.Key] {
			return ErrInvalidParameter
		}
		seen[key.Key] = true
	}
	for _, p := range o.Personalities {
		if !printable(p.Name) || len(p.Name) > 32 || p.Top > p.Bottom || p.Bottom >= 25 || p.Draw == nil {
			return ErrInvalidParameter
		}
	}
	return nil
}

func (o Setup) apply(policy EncodingErrors) error {
	if o.ConfigFile != "" {
		f, _ := native.Lookup("od_config_filename")
		f.SetText(o.ConfigFile)
	}
	if o.Port != nil {
		if err := failure("select port", native.SetPort(*o.Port)); err != nil {
			return err
		}
	}
	if o.EightBit != nil {
		if err := failure("eight-bit path", native.SetEightBit(*o.EightBit)); err != nil {
			return err
		}
	}
	if o.BeforeInit != nil {
		if err := updateSettings(policy, true, o.BeforeInit); err != nil {
			return err
		}
	}
	h := o.Hooks
	hooks := native.Hooks{
		BeforeExit: func() {
			reason, level, hangup, minutes, ansi, rip := native.ExitInfo()
			savedExit.Store(&ExitInfo{ExitReason(reason), level, hangup, minutes, ansi, rip})
			if h.BeforeExit != nil {
				withHook(policy, false, h.BeforeExit)
			}
		},
		AfterChat:   bindHook(policy, h.AfterChat),
		BeforeShell: bindHook(policy, h.BeforeShell), AfterShell: bindHook(policy, h.AfterShell),
		Kernel: bindHook(policy, h.Kernel), Help: h.Help, Configure: h.Configure, Usage: h.Usage,
		HotKeys: map[uint16]func(){},
	}
	if h.BeforeChat != nil {
		hooks.BeforeChat = func() (allow bool) {
			withHook(policy, false, func(c *HookContext) { allow = h.BeforeChat(c) })
			return
		}
	}
	if h.MissingFile != nil {
		hooks.MissingFile = func() (local bool) {
			withHook(policy, true, func(c *HookContext) { local = h.MissingFile(c) })
			return
		}
	}
	if h.LocalInput != nil {
		hooks.LocalInput = func(key uint16) { withHook(policy, false, func(c *HookContext) { h.LocalInput(c, key) }) }
	}
	if h.TimeMessage != nil {
		hooks.TimeMessage = func(text string) { withHook(policy, false, func(c *HookContext) { h.TimeMessage(c, decode437(text)) }) }
	}
	if h.ConfigLine != nil {
		hooks.ConfigLine = func(k, v string) {
			withHook(policy, true, func(c *HookContext) { h.ConfigLine(c, decode437(k), decode437(v)) })
		}
	}
	if h.Argument != nil {
		hooks.Argument = func(k, v string) { withHook(policy, true, func(c *HookContext) { h.Argument(c, k, v) }) }
	}
	if h.Flag != nil {
		hooks.Flag = func(k string) (handled bool) {
			withHook(policy, true, func(c *HookContext) { handled = h.Flag(c, k) })
			return
		}
	}
	for _, key := range o.HotKeys {
		if err := failure("hot key", native.AddHotKey(key.Key)); err != nil {
			return err
		}
		hooks.HotKeys[key.Key] = bindHook(policy, key.Run)
	}
	bindDraw := func(draw PersonalityFunc) func(byte) {
		return func(op byte) {
			withHook(policy, false, func(ctx *HookContext) {
				draw(&Console{ctx}, PersonalityOperation(op))
			})
		}
	}
	if o.DefaultDraw != nil {
		hooks.DefaultDraw = bindDraw(o.DefaultDraw)
	}
	for i, p := range o.Personalities {
		if err := failure("add personality", native.AddPersonality(i, p.Name, p.Top, p.Bottom)); err != nil {
			return err
		}
		hooks.Personalities = append(hooks.Personalities, bindDraw(p.Draw))
	}
	native.Install(hooks, o.ConfigFile != "" || o.UseDefaultConfig, o.MultiplePersonalities || len(o.Personalities) > 0, byte(o.DefaultPersonality), o.EnableLog)
	if o.GUICommandLine != nil {
		return failure("GUI launcher options", native.ParseGUI(*o.GUICommandLine))
	}
	if o.Arguments != nil {
		return failure("launcher options", native.ParseArgs(append([]string{"door"}, o.Arguments...)))
	}
	return nil
}
