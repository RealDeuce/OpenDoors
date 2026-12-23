//go:build !opendoors_system

package opendoors_test

import (
	"testing"

	od "github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

func init() { requireConsole = true }

func TestDefaultPersonality(t *testing.T) {
	t.Run("custom", func(t *testing.T) {
		isolated(t, "TestDefaultPersonality", "custom", false, func(t *testing.T) {
			cfg := od.Config{Local: true, Silent: true}
			var called bool
			setup := od.Setup{DefaultDraw: func(c *od.Console, op od.PersonalityOperation) {
				if op == od.InitializePersonality {
					called = true
				}
			}}
			must(t, cfg.RunWith(setup, func(*od.Door) error {
				if !called {
					t.Fatal("missing default personality callback")
				}
				return nil
			}))
		})
	})
}
