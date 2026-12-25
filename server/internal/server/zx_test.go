package server

import (
	"testing"
	"time"

	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/zx"
)

// TestZXAgainstBots: a ZX Spectrum (two classes in each cell of eight by
// eight) plays three holes against two bots. Every scene it is sent is one
// the server drew, fits the client's store and obeys its cells.
func TestZXAgainstBots(t *testing.T) {
	rig := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 2, proto.SetClock: 0})
	caps := project.Presets["zx"]
	player := rig.dial("dev1", "zx", caps, false)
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
			for cell := 0; cell < zx.PicR*zx.Cols; cell++ {
				var seen [proto.NClasses]bool
				count := 0
				for idx := 0; idx < zx.Cell*zx.Cell; idx++ {
					class := player.Scene.Pix[(cell/zx.Cols*zx.Cell+idx/zx.Cell)*zx.PicW+cell%zx.Cols*zx.Cell+idx%zx.Cell]
					if !seen[class] {
						seen[class] = true
						count++
					}
				}
				if count > 2 {
					t.Fatalf("scene %d: %d classes in cell %d", player.SV, count, cell)
				}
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
	if swings < 6 || scenes < swings || biggest > zx.Scene {
		t.Errorf("%d swings, %d scenes, the biggest %d bytes", swings, scenes, biggest)
	}
	t.Logf("%d swings, %d scenes, the biggest %d bytes, %d bytes in", swings, scenes, biggest, player.BytesIn)
	player.Bye()
}
