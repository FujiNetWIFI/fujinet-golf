package server

import (
	"testing"
	"time"

	"fujigolf/internal/project"
	"fujigolf/internal/proto"
)

// TestA78AgainstBots: an Atari 7800 plays three holes against two bots.
// Every scene it is sent is one the server drew and is no bigger than the
// built-in courses' were when the client was measured.
func TestA78AgainstBots(t *testing.T) {
	rig := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 2, proto.SetClock: 0})
	caps := project.Presets["atari7800"]
	player := rig.dial("dev1", "atari7800", caps, false)
	seq, _ := player.Act(proto.ActStart)
	if err := player.Until(5*time.Second, func() bool { return player.Acked == seq }); err != nil || player.Phase() != proto.PhPlay {
		t.Fatalf("start: phase %d: %v", player.Phase(), err)
	}
	swings, scenes, checked, biggest := 0, 0, 0, 0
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
			biggest = max(biggest, player.SceneLen)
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
	if swings < 6 || scenes < swings || biggest > 2048 {
		t.Errorf("%d swings, %d scenes, the biggest %d bytes", swings, scenes, biggest)
	}
	t.Logf("%d swings, %d scenes, the biggest %d bytes, %d bytes in", swings, scenes, biggest, player.BytesIn)
	player.Bye()
}
