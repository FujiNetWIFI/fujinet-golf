package server

import (
	"fmt"
	"strings"
	"testing"
	"time"

	"fujigolf/internal/client"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
)

// wordy is a preset's client with a row of commentary n letters wide.
func wordy(name string, n int) project.Caps {
	cp := project.Presets[name]
	cp.Text = n
	return cp
}

// play has every client do its part until stop, or fails.
func play(t *testing.T, all []*client.Client, stop func() bool) {
	t.Helper()
	for end := time.Now().Add(90 * time.Second); !stop(); {
		if time.Now().After(end) {
			t.Fatalf("still waiting: phase %d hole %d turn %d sub %d", all[0].Phase(), all[0].State[proto.OHole], all[0].State[proto.OTurn], all[0].Sub())
		}
		for _, c := range all {
			if _, err := c.Step(2 * time.Millisecond); err != nil && err.Error() != "client: timeout" {
				t.Fatal(err)
			}
			if c.SceneErr != nil {
				t.Fatal(c.SceneErr)
			}
			if _, err := c.Auto(); err != nil {
				t.Fatal(err)
			}
			if c.Phase() == proto.PhCard && c.Seat() != proto.NoSeat {
				c.Act(proto.ActDone)
			}
		}
	}
}

func until(t *testing.T, c *client.Client, what string, ok func() bool) {
	t.Helper()
	if err := c.Until(5*time.Second, ok); err != nil {
		t.Fatalf("%s: %v (seat %d, text %q)", what, err, c.Seat(), c.Text)
	}
}

// TestWatchAndSit: over the wire, in turn and all at once: watch, sit down
// in the middle of the round, stand, sit again; the words fit each client's
// row, a client that did not ask for them gets none, and spectators see
// every shot to its end.
func TestWatchAndSit(t *testing.T) {
	for _, together := range []int{proto.PlayTurns, proto.PlayTogether} {
		t.Run(fmt.Sprint("play", together), func(t *testing.T) {
			r := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 1, proto.SetClock: 0, proto.SetPlay: together})
			a := r.dial("dev1", "ann", wordy("atari", 40), false)
			w := r.dial("dev1", "bob", wordy("intv", 20), true)
			old := r.dial("dev1", "", project.Presets["mono"], true)
			if w.Seat() != proto.NoSeat {
				t.Fatalf("a spectator in seat %d", w.Seat())
			}
			until(t, a, "the spectators' names", func() bool { return a.Text[proto.TextWatch] == "WATCHING: BOB +1" })
			// a spectator is no host
			w.Act(proto.ActStart)
			w.Act(proto.ActSet, proto.SetBots, 7)
			// everyone stands: nobody can start, till one sits down
			a.Act(proto.ActLeave)
			until(t, a, "standing in the waiting room", func() bool { return a.Seat() == proto.NoSeat && a.State[proto.OHost] == proto.NoSeat })
			seq, _ := a.Act(proto.ActStart)
			until(t, a, "the answer", func() bool { return a.Acked == seq })
			if a.Phase() != proto.PhWait || a.State[proto.OSet+proto.SetBots] != 1 {
				t.Fatal("a spectator started the round, or changed it")
			}
			a.Act(proto.ActSit)
			until(t, a, "sitting", func() bool { return a.Seat() == 0 && a.State[proto.OHost] == 0 })
			a.Act(proto.ActStart)

			all := []*client.Client{a, w, old}
			checkWords := func() {
				for _, c := range all {
					for _, s := range c.Text {
						if len(s) > c.Caps.Text {
							t.Fatalf("%q in a row of %d", s, c.Caps.Text)
						}
					}
				}
			}
			saw := map[string]bool{}
			hole := func(n int) func() bool {
				return func() bool {
					checkWords()
					saw[w.Text[proto.TextTalk]] = true
					return a.Phase() == proto.PhPlay && int(a.State[proto.ORoundAt]) == n && a.State[proto.OStroke] > 1
				}
			}
			play(t, all, hole(0))
			if w.Subject() == proto.NoSeat {
				t.Error("a spectator follows nobody")
			}
			w.Act(proto.ActSit)
			until(t, w, "sitting in the middle", func() bool { return w.Seat() != proto.NoSeat })
			seat := w.Seat()
			play(t, all, hole(1))
			card := w.State[proto.OCard+seat*proto.MaxHoles]
			w.Act(proto.ActLeave)
			until(t, w, "standing in the middle", func() bool { return w.Seat() == proto.NoSeat })
			if f := w.State[proto.OSeats+seat*proto.SeatRec+proto.SFlags]; f&proto.SfHuman != 0 {
				t.Errorf("the seat's flags are %x", f)
			}
			play(t, all, hole(2))
			w.Act(proto.ActSit)
			until(t, w, "sitting again", func() bool { return w.Seat() != proto.NoSeat })
			if w.Seat() != seat || w.State[proto.OCard+seat*proto.MaxHoles] != card || card == 0 {
				t.Errorf("seat %d, first hole %d; it was %d, %d", w.Seat(), w.State[proto.OCard+w.Seat()*proto.MaxHoles], seat, card)
			}
			play(t, all, func() bool { checkWords(); return a.Phase() == proto.PhOver })
			if old.Texts != 0 {
				t.Errorf("a client that did not ask for words got %d", old.Texts)
			}
			if len(saw) < 3 {
				t.Errorf("the spectator read only %v", saw)
			}
			// lost and found: the words come again with the rest
			talk := a.Text[proto.TextTalk]
			if talk == "" {
				until(t, a, "the last words", func() bool { return a.Text[proto.TextTalk] != "" })
			}
			a.Text = [proto.NTexts]string{}
			a.Resync()
			until(t, a, "the words after a resync", func() bool {
				return a.Text[proto.TextTalk] != "" && strings.HasPrefix(a.Text[proto.TextWatch], "WATCHING")
			})
		})
	}
}

// TestLinkDrops: a player whose link drops has their seat again when they
// come back, a spectator is a spectator, and a ninth person is told why
// they only watch.
func TestLinkDrops(t *testing.T) {
	r := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 0, proto.SetClock: 0})
	var in []*client.Client
	for i := 0; i < proto.Seats; i++ {
		in = append(in, r.dial("dev2", fmt.Sprint("P", i), wordy("atari", 40), false))
	}
	ninth := r.dial("dev2", "LATE", wordy("atari", 16), false)
	until(t, ninth, "a full room", func() bool { return ninth.Text[proto.TextWatch] == "THE ROOM IS FULL" })
	in[0].Act(proto.ActStart)
	until(t, in[3], "the start", func() bool { return in[3].Phase() == proto.PhPlay })
	in[3].Close()
	room := r.s.Room("dev2")
	for end := time.Now().Add(5 * time.Second); ; time.Sleep(time.Millisecond) {
		room.mu.Lock()
		away := room.g.Seats[3].Away
		room.mu.Unlock()
		if away {
			break
		}
		if time.Now().After(end) {
			t.Fatal("the link's going was not noticed")
		}
	}
	ninth.Act(proto.ActSit) // the seat is not free: its player may come back
	if c := r.dial("dev2", "P3", wordy("atari", 40), false); c.Seat() != 3 {
		t.Errorf("back in seat %d", c.Seat())
	}
	in[5].Act(proto.ActLeave)
	until(t, in[5], "standing", func() bool { return in[5].Seat() == proto.NoSeat })
	in[5].Close()
	c := r.dial("dev2", "P5", wordy("atari", 40), true)
	if c.Seat() != proto.NoSeat {
		t.Errorf("a spectator came back in seat %d", c.Seat())
	}
	ninth.Act(proto.ActSit)
	until(t, ninth, "the seat that came free", func() bool { return ninth.Seat() == 5 && ninth.Text[proto.TextWatch] == "WATCHING: P5" })
}
