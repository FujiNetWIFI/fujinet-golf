package server

import (
	"testing"
	"time"

	"fujigolf/internal/astro"
	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
)

// TestAstroAgainstBots: a Bally Astrocade plays a round against bots. Its
// HELLO is the long one (the split family's most writes ride it); every
// scene it is sent decodes, has no more bands than it asked for, and makes
// a table of them that its 4K holds; and the table's first block leaves
// slot 0 black on both sides, as the rows of words over the picture have
// it.
func TestAstroAgainstBots(t *testing.T) {
	rigged := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 2, proto.SetClock: 0})
	caps := project.Presets["astro"]
	if caps.HelloLen() != proto.HelloLenPal {
		t.Fatalf("hello: %d bytes", caps.HelloLen())
	}
	player := rigged.dial("dev1", "astro", caps, false)
	seq, _ := player.Act(proto.ActStart)
	if err := player.Until(5*time.Second, func() bool { return player.Acked == seq }); err != nil || player.Phase() != proto.PhPlay {
		t.Fatalf("start: phase %d: %v", player.Phase(), err)
	}
	swings, scenes, checked, biggest, most, longest := 0, 0, 0, 0, 0, 0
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
			most = max(most, len(player.Scene.Split))
			if len(player.Scene.Split) > caps.Bands() {
				t.Fatalf("scene %d: %d bands", player.SV, len(player.Scene.Split))
			}
			top, rest := astro.Table(look.AstroBands(player.Scene), astro.Client, 0)
			longest = max(longest, len(top)+len(rest))
			if len(top)+len(rest) > project.AstroTable {
				t.Fatalf("scene %d: a table of %d bytes", player.SV, len(top)+len(rest))
			}
			if top[3] != astro.Black || top[7] != astro.Black {
				t.Fatalf("scene %d: the first band's slot 0 is %02X and %02X", player.SV, top[3], top[7])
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
	if swings < 6 || scenes < swings || biggest > 1000 {
		t.Fatalf("%d swings, %d scenes, the biggest %d bytes", swings, scenes, biggest)
	}
	t.Logf("%d swings, %d scenes, the biggest %d bytes, at most %d bands, the longest table %d bytes of %d", swings, scenes, biggest, most, longest, project.AstroTable)
}
