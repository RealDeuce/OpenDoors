// A separate test executable can install native callbacks without adding
// hooks to the binding or changing the library's public interface.
package main

/*
#include <stddef.h>
#include <OpenDoor.h>

static tODControl *state;
static void (*previous)(void);
static int exits;

static void count_exit(void) {
    exits++;
    previous();
    state->od_error = ERR_FILEOPEN;
}

static void leave(void) {
    state->od_ker_exec = NULL;
    od_exit(0, FALSE);
}

static void watch(int automatic) {
    state = od_control_get();
    previous = state->od_before_exit;
    state->od_before_exit = count_exit;
    if (automatic)
        state->od_ker_exec = leave;
}

static void request_exit(void) { state->od_ker_exec = leave; }
static void chats(void) {
    int i;
    for(i = 0; i < 17; ++i) {
        state->od_cbefore_chat();
        state->od_cafter_chat();
    }
}
static int count(void) { return exits; }
static int closed(void) { return od_control_get() == NULL; }
*/
import "C"

import (
	"errors"
	"fmt"
	"os"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

func main() {
	cfg := opendoors.Config{Local: true, Silent: true}
	marker := errors.New("application")
	mode := os.Args[1]
	switch mode {
	case "notifications":
		cfg.Notifications = true
		err := cfg.Run(func(d *opendoors.Door) error {
			C.watch(1)
			C.chats()
			batch, err := d.DrainNotifications()
			if err != nil || len(batch) != 33 || batch[0].Kind != opendoors.ChatStarted || batch[31].Kind != opendoors.ChatEnded || batch[32].Kind != opendoors.Overflow || batch[32].Dropped != 2 {
				panic("lost callbacks")
			}
			if !errors.Is(d.Poll(), opendoors.ErrSessionEnded) {
				panic("lost session end")
			}
			batch, err = d.DrainNotifications()
			if err != nil || len(batch) != 1 || batch[0].Kind != opendoors.SessionEnding {
				panic("lost exit notification")
			}
			return nil
		})
		if err != nil {
			panic(err)
		}
	case "release":
		cfg.Registry = "VOTE.SYN"
		err := cfg.Run(func(d *opendoors.Door) error {
			err := d.WithReservation("VoteUsers", 0, func() error {
				if C.od_reserve_end() == 0 {
					panic("no reservation")
				}
				return marker
			})
			if !errors.Is(err, marker) || !errors.Is(err, opendoors.ErrInvalidParameter) {
				panic(fmt.Sprintf("lost release error: %v", err))
			}
			C.watch(1)
			if !errors.Is(d.Poll(), opendoors.ErrSessionEnded) {
				panic("no shutdown")
			}
			return nil
		})
		if err != nil {
			panic(err)
		}
	case "scope":
		err := cfg.Run(func(d *opendoors.Door) error {
			C.watch(0)
			check := func(want C.BOOL) {
				if C.od_enable_unsolicited_output(want) != want {
					panic("incorrect suppression state")
				}
			}
			check(1)
			err := d.WithUnsolicitedOutputDisabled(func() error {
				check(0)
				if !errors.Is(d.WithUnsolicitedOutputDisabled(func() error { return marker }), marker) {
					panic("lost inner failure")
				}
				check(0)
				return nil
			})
			if err != nil {
				panic(err)
			}
			check(1)
			func() {
				defer func() {
					if recover() != marker {
						panic("lost suppression panic")
					}
				}()
				d.WithUnsolicitedOutputDisabled(func() error { panic(marker) })
			}()
			check(1)
			err = d.WithUnsolicitedOutputDisabled(func() error {
				C.request_exit()
				return marker
			})
			if !errors.Is(err, marker) || !errors.Is(err, opendoors.ErrSessionEnded) {
				panic(fmt.Sprintf("unexpected restore result: %v", err))
			}
			return nil
		})
		if err != nil {
			panic(err)
		}
	case "automatic":
		err := cfg.Run(func(d *opendoors.Door) error {
			C.watch(1)
			for i := 0; i < 2; i++ {
				if !errors.Is(d.Poll(), opendoors.ErrSessionEnded) {
					panic("missed cooperative shutdown")
				}
			}
			return nil
		})
		if err != nil {
			panic(err)
		}
	case "both":
		err := cfg.Run(func(d *opendoors.Door) error {
			C.watch(0)
			return marker
		})
		var op *opendoors.OpError
		if !errors.Is(err, marker) || !errors.As(err, &op) || op.Op != "shutdown" ||
			op.NativeCode != C.ERR_FILEOPEN || !errors.Is(err, opendoors.ErrNative) {
			panic(fmt.Sprintf("missing application or cleanup failure: %v", err))
		}
	case "panic":
		func() {
			defer func() {
				if recover() != marker {
					panic("lost panic")
				}
			}()
			cfg.Run(func(d *opendoors.Door) error {
				C.watch(0)
				panic(marker)
			})
		}()
	default:
		panic("unknown test")
	}
	if C.count() != 1 || C.closed() == 0 {
		panic("expected one returning shutdown")
	}
	fmt.Println("closed once")
}
