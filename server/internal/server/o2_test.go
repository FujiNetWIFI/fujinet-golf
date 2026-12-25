package server

import (
	"testing"
	"time"

	"fujigolf/internal/o2"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
)

// TestO2AgainstBots: an Odyssey 2 plays a round against bots. Every scene
// it is sent decodes, is small enough for the kilobyte its client reads it
// from, and holds no more of the chip's bands and characters than it asked
// for; a shot's script comes in pieces of the 64 bytes it has for one.
func TestO2AgainstBots(t *testing.T) {
	rigged := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 2, proto.SetClock: 0})
	caps := project.Presets["o2"]
	player := rigged.dial("dev1", "o2", caps, false)
	seq, _ := player.Act(proto.ActStart)
	if err := player.Until(5*time.Second, func() bool { return player.Acked == seq }); err != nil || player.Phase() != proto.PhPlay {
		t.Fatalf("start: phase %d: %v", player.Phase(), err)
	}
	swings, scenes, checked, biggest, most := 0, 0, 0, 0, 0
	deadline := time.Now().Add(120 * time.Second)
	for player.Phase() != proto.PhOver {
		if time.Now().After(deadline) {
			t.Fatalf("still playing: phase %d hole %d", player.Phase(), player.State[proto.OHole])
		}
		if _, err := player.Step(2 * time.Millisecond); err != nil && err.Error() != "client: timeout" {
			t.Fatal(err)
		}
		if player.SceneErr != nil {
			t.Fatalf("scene: %v", player.SceneErr)
		}
		if player.Scene != nil && player.Scenes != checked {
			checked = player.Scenes
			scenes++
			pic := player.Scene.Vdc
			biggest = max(biggest, player.SceneLen)
			most = max(most, len(pic.Bands))
			if len(pic.Bands) > o2.MaxBands || len(pic.Quads) > o2.MaxQuads || len(pic.Singles) > caps.VdcSingles(player.Scene.Kind) {
				t.Fatalf("scene %d: %d bands, %d quads, %d singles", player.SV, len(pic.Bands), len(pic.Quads), len(pic.Singles))
			}
		}
		if did, err := player.Auto(); err != nil {
			t.Fatal(err)
		} else if did == "swing" {
			swings++
		}
		if player.Phase() == proto.PhCard {
			player.Act(proto.ActDone)
		}
	}
	for hole := 0; hole < 3; hole++ {
		if strokes := player.State[proto.OCard+hole]; strokes < 1 || strokes > 12 {
			t.Errorf("card: hole %d: %d", hole+1, strokes)
		}
	}
	if swings < 6 || scenes < swings || biggest > 200 {
		t.Fatalf("%d swings, %d scenes, the biggest %d bytes", swings, scenes, biggest)
	}
	t.Logf("%d swings, %d scenes, the biggest %d bytes, at most %d bands", swings, scenes, biggest, most)
}
