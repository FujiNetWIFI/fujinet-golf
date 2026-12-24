package server

import (
	"sort"
	"testing"
	"time"

	"fujigolf/internal/h19"
	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
)

// TestH19AgainstBots: a Heathkit H89, in each of its looks, plays a round
// against two bots. Every scene it is sent is its 64 by 22 cells, no
// pattern is anything but its ink on its paper, and what the scenes cost
// its terminal's line, each after the one before as its client sends them,
// is logged: that line is what the port is measured by.
func TestH19AgainstBots(t *testing.T) {
	for idx := range h19.Looks {
		style := &h19.Looks[idx]
		bench := newRig(t, map[int]int{proto.SetHoles: proto.HolesFront, proto.SetBots: 2, proto.SetClock: 0})
		caps := project.H19Caps(style)
		if err := caps.Check(); err != nil {
			t.Fatal(err)
		}
		cli := bench.dial("dev1", "h89", caps, false)
		seq, _ := cli.Act(proto.ActStart)
		if err := cli.Until(5*time.Second, func() bool { return cli.Acked == seq }); err != nil || cli.Phase() != proto.PhPlay {
			t.Fatalf("%s: start: phase %d: %v", style.Name, cli.Phase(), err)
		}
		term := h19.NewTerm()
		costs := map[int][]int{}
		swings, checked, biggest := 0, 0, 0
		carded := false
		deadline := time.Now().Add(240 * time.Second)
		for cli.Phase() != proto.PhOver {
			if time.Now().After(deadline) {
				t.Fatalf("%s: still playing: phase %d hole %d", style.Name, cli.Phase(), cli.State[proto.OHole])
			}
			if _, err := cli.Step(2 * time.Millisecond); err != nil && err.Error() != "client: timeout" {
				t.Fatal(err)
			}
			if cli.SceneErr != nil {
				t.Fatalf("%s: scene: %v", style.Name, cli.SceneErr)
			}
			if cli.Scene != nil && cli.Scenes != checked {
				checked = cli.Scenes
				biggest = max(biggest, cli.SceneLen)
				if len(cli.Scene.Cells) != h19.PicCols*h19.PicRows {
					t.Fatalf("%s: scene %d has %d cells", style.Name, cli.SV, len(cli.Scene.Cells))
				}
				for _, cell := range cli.Scene.Cells {
					if cell.Card != 0 && (caps.Fg&(1<<cell.Fg) == 0 || caps.Fg2&(1<<cell.Bg) == 0) {
						t.Fatalf("%s: a pattern of class %d on class %d", style.Name, cell.Fg, cell.Bg)
					}
				}
				if carded { // the scorecard was over the picture: a new screen
					term.Clear()
					carded = false
				}
				scr := h19.NewScreen()
				look.H19Picture(scr, style, cli.Scene)
				before := len(term.Out)
				term.Show(scr)
				costs[cli.Scene.Kind] = append(costs[cli.Scene.Kind], len(term.Out)-before)
			}
			if did, err := cli.Auto(); err != nil {
				t.Fatal(err)
			} else if did == "swing" {
				swings++
			}
			if cli.Phase() == proto.PhCard {
				carded = true
				cli.Act(proto.ActDone)
			}
		}
		if swings < 18 || biggest > 1024 {
			t.Errorf("%s: %d swings, the biggest scene %d bytes", style.Name, swings, biggest)
		}
		for kind, name := range []string{"view", "putt", "map"} {
			list := costs[kind]
			if len(list) == 0 {
				continue
			}
			sort.Ints(list)
			half, most, top := list[len(list)/2], list[len(list)*9/10], list[len(list)-1]
			t.Logf("%-8s %s: %3d scenes: bytes median %4d, nine in ten %4d, most %4d: %.2f, %.2f, %.2f s at 9600 baud",
				style.Name, name, len(list), half, most, top, h19.Seconds(half, 9600), h19.Seconds(most, 9600), h19.Seconds(top, 9600))
			if top > 1500 {
				t.Errorf("%s: a %s of %d bytes to the terminal", style.Name, name, top)
			}
		}
		t.Logf("%-8s %d swings, the biggest scene %d bytes on the link, %d bytes in; of %d bytes to the terminal %d moved the cursor, %d switched the video, %d wiped",
			style.Name, swings, biggest, cli.BytesIn, len(term.Out), term.Moved, term.Switched, term.Wiped)
		cli.Bye()
	}
}
