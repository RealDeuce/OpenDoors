package opendoors_test

import (
	"errors"
	"strings"
	"testing"
	"time"

	od "github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

func TestSettings(t *testing.T) {
	t.Run("records", func(t *testing.T) {
		isolated(t, "TestSettings", "records", true, func(t *testing.T) {
			cfg, _ := remote(t, false, "UTF-8", true)
			must(t, cfg.Run(func(d *od.Door) error {
				budget, at, err := d.SampleTime()
				must(t, err)
				now, err := d.Elapsed()
				must(t, err)
				effective, err := d.EffectiveTime()
				must(t, err)
				if at > now || budget.Source != effective.Source {
					t.Fatal(budget, at, now, effective)
				}
				original, err := d.Settings()
				must(t, err)
				if original.Connection.InfoType != od.DropBBSDev || original.System.Name != "Fixture" {
					t.Fatal(original.Connection.InfoType, original.System.Name)
				}
				for index, change := range []func(*od.Settings){
					func(s *od.Settings) { s.State.ReturnOnExit = false },
					func(s *od.Settings) { s.Keys.HotKeyCount = 17 },
					func(s *od.Settings) { s.Caller.Alias = strings.Repeat("é", 18) },
					func(s *od.Settings) { s.Prompts.TimeWarning = strings.Repeat("!", 79) + "%d" },
					func(s *od.Settings) { s.Options.LogMessages[5] = "%s" },
					func(s *od.Settings) { s.Connection.Port++ },
					func(s *od.Settings) { s.Options.Paging = 42 },
				} {
					err = d.UpdateSettings(func(s *od.Settings) error { change(s); return nil })
					if !errors.Is(err, od.ErrInvalidParameter) {
						t.Fatalf("bad record %d accepted: %v", index, err)
					}
				}
				must(t, d.UpdateSettings(func(s *od.Settings) error {
					s.Caller.LoginSecurity = 42
					s.Caller.Security = 77
					s.Caller.UserXIRecord = 123456
					s.Caller.SubscriptionExpiryDate = "12-31-26"
					s.Caller.Address[2] = "café"
					s.Caller.NetCredit = 4_000_000_000
					s.Caller.AccountCredit = 3_000_000_000
					s.Caller.ScreenWidth = 400
					s.Caller.Alias = "東京"
					s.Caller.MenuStack[49] = "end"
					s.Caller.CombinedRecord[199] = 0xfe
					s.System.BusyPerDay[6] = -1
					s.Prompts.Month[11] = "Déc"
					s.Options.BoxChars[od.BoxTop] = '*'
					s.Options.Disabled |= od.DisableTimeout
					s.Options.Paging = od.PageDisabled
					s.Options.ExitLevels[od.ExitInactivity] = 9
					return nil
				}))
				got, err := d.Settings()
				must(t, err)
				if got.Caller.LoginSecurity != 42 || got.Caller.Security != 77 {
					t.Fatalf("login security = %d, current security = %d", got.Caller.LoginSecurity, got.Caller.Security)
				}
				if got.Caller.UserXIRecord != 123456 || got.Caller.SubscriptionExpiryDate != "12-31-26" {
					t.Fatalf("USERSXI.BBS record = %d, subscription expiry = %q", got.Caller.UserXIRecord, got.Caller.SubscriptionExpiryDate)
				}
				if got.Caller.AccountCredit != 3_000_000_000 || got.Caller.ScreenWidth != 400 {
					t.Fatalf("account credit %d, width %d", got.Caller.AccountCredit, got.Caller.ScreenWidth)
				}
				if got.Caller.NetCredit != 4_000_000_000 {
					t.Fatalf("NetMail credit = %d", got.Caller.NetCredit)
				}
				if got.Caller.Address[2] != "café" || got.Caller.Alias != "東京" || got.Caller.MenuStack[49] != "end" || got.Caller.CombinedRecord[199] != 0xfe || got.System.BusyPerDay[6] != -1 || got.Prompts.Month[11] != "Déc" || got.Options.BoxChars[1] != '*' || got.Options.ExitLevels[5] != 9 || got.Options.Disabled&od.DisableTimeout == 0 {
					t.Fatal("field round trip")
				}
				marker := errors.New("cancel")
				if err := d.UpdateSettings(func(v *od.Settings) error { v.Caller.Alias = "changed"; return marker }); err != marker {
					t.Fatal(err)
				}
				user, err := d.User()
				must(t, err)
				if user.Alias != "東京" {
					t.Fatal(user.Alias)
				}
				return nil
			}))
		})
	})
}

func TestOperatorHooks(t *testing.T) {
	t.Run("before-exit", func(t *testing.T) {
		isolated(t, "TestOperatorHooks", "before-exit", false, func(t *testing.T) {
			var balance int16
			var saved od.ExitInfo
			cfg := od.Config{Local: true, Silent: true}
			setup := od.Setup{Hooks: od.Hooks{BeforeExit: func(context *od.HookContext) {
				s, err := context.Settings()
				if err != nil {
					panic(err)
				}
				balance = s.Caller.Minutes
				var ok bool
				if _, ready := od.LastWritebackInfo(); ready {
					panic("premature result")
				}
				if _, ready := od.LastWritebackError(); ready {
					panic("early writeback")
				}
				saved, ok = od.LastExitInfo()
				if !ok || saved.MinutesRemaining != balance || saved.Reason != od.ReasonExplicit || saved.Hangup {
					panic("missing exit snapshot")
				}
			}}}
			must(t, cfg.RunWith(setup, func(d *od.Door) error {
				if _, ok := d.ExitInfo(); ok {
					t.Fatal("early snapshot")
				}
				for _, invalid := range []time.Duration{-time.Second, time.Millisecond, 1 << 32 * time.Second} {
					if !errors.Is(d.SetDoorTimeLimit(invalid, 0), od.ErrInvalidParameter) ||
						!errors.Is(d.SetDoorTimeLimit(time.Minute, invalid), od.ErrInvalidParameter) {
						t.Fatal("invalid door allowance accepted", invalid)
					}
				}
				message := "a\x00b"
				if !errors.Is(d.SetDoorMessages(&message, nil), od.ErrInvalidParameter) ||
					!errors.Is(d.SetDoorDeadline(-time.Second, 0), od.ErrInvalidParameter) {
					t.Fatal("bad door deadline or message accepted")
				}
				must(t, d.SetDoorTimeLimit(time.Minute, 0))
				must(t, d.SetDoorTimeLimit(0, 0))
				must(t, d.SetSilent(false))
				s, err := d.Settings()
				must(t, err)
				if s.Options.SilentMode {
					t.Fatal("still silent")
				}
				return d.SetSilent(true)
			}))
			if got, ok := od.LastExitInfo(); !ok || got != saved {
				t.Fatal(got, ok)
			}
			if info, ok := od.LastWritebackInfo(); !ok || info != (od.WritebackInfo{Issue: od.WritebackOK}) {
				t.Fatalf("writeback: %+v", info)
			}
			if code, ok := od.LastWritebackError(); !ok || code != 0 {
				t.Fatal(code, ok)
			}
			if balance != 60 {
				t.Fatal(balance)
			}
		})
	})
}

func TestHookLifetime(t *testing.T) {
	t.Run("panic", func(t *testing.T) {
		isolated(t, "TestHookLifetime", "panic", false, func(t *testing.T) {
			cfg := od.Config{Local: true, Silent: true}
			var retained od.HookContext
			var door *od.Door
			marker := errors.New("kernel callback")
			setup := od.Setup{Hooks: od.Hooks{Kernel: func(ctx *od.HookContext) {
				retained = *ctx
				if err := ctx.UpdateSettings(func(s *od.Settings) error {
					s.Caller.Uploads = 17
					return nil
				}); err != nil {
					panic(err)
				}
				panic(marker)
			}}}
			defer func() {
				if r := recover(); r != marker {
					t.Fatalf("panic = %v", r)
				}
				if door == nil || !errors.Is(door.Poll(), od.ErrSessionEnded) {
					t.Fatal("session still active")
				}
				if _, err := retained.Settings(); !errors.Is(err, od.ErrSessionEnded) {
					t.Fatal(err)
				}
				if err := retained.UpdateSettings(nil); !errors.Is(err, od.ErrSessionEnded) {
					t.Fatal(err)
				}
			}()
			err := cfg.RunWith(setup, func(d *od.Door) error {
				door = d
				must(t, d.Poll())
				got, err := d.Settings()
				must(t, err)
				if got.Caller.Uploads != 17 {
					t.Fatal(got.Caller.Uploads)
				}
				return nil
			})
			t.Fatal(err)
		})
	})
	t.Run("setup", func(t *testing.T) {
		isolated(t, "TestHookLifetime", "setup", false, func(t *testing.T) {
			cfg := od.Config{Local: true, Silent: true}
			unexpected := func(*od.Door) error { t.Fatal("session started"); return nil }
			if err := cfg.RunWith(od.Setup{Arguments: []string{"a\x00"}}, unexpected); !errors.Is(err, od.ErrInvalidParameter) {
				t.Fatal(err)
			}
			marker := errors.New("startup cancelled")
			err := cfg.RunWith(od.Setup{BeforeInit: func(*od.Settings) error { return marker }}, unexpected)
			if !errors.Is(err, marker) || !errors.Is(err, od.ErrInitialization) {
				t.Fatal(err)
			}
			if err := cfg.Run(unexpected); !errors.Is(err, od.ErrAlreadyInitialized) {
				t.Fatal(err)
			}
		})
	})
}
