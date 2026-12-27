package look

import (
	"testing"

	"fujigolf/courses"
	"fujigolf/internal/apple2gs"
	"fujigolf/internal/course"
	"fujigolf/internal/ibmpc"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// TestApple2gsScenes: in the built-in courses' views no class is in rows
// whose palettes do not have it: the sky under the horizon or on the map,
// the ground's over the horizon.
func TestApple2gsScenes(t *testing.T) {
	caps := project.Presets["a2gs"]
	for _, name := range courses.Order {
		raw, err := courses.FS.ReadFile(name)
		if err != nil {
			t.Fatal(err)
		}
		crs, err := course.Parse(raw)
		if err != nil {
			t.Fatal(err)
		}
		for num := range crs.Holes {
			hole := &crs.Holes[num]
			cams := []*project.Camera{project.Map(caps, hole)}
			for part := 0.0; part < 0.95; part += 0.13 {
				ball := hole.Tee.Add(hole.Pin.Sub(hole.Tee).Mul(part))
				for turn := -0.6; turn <= 0.6; turn += 0.3 {
					cams = append(cams, project.View(caps, ball, ball.Heading(hole.Pin)+turn))
				}
			}
			for _, yards := range []float64{2, 6, 14} {
				cams = append(cams, project.Putt(caps, hole.Pin.Add(course.Dir(hole.Pin.Heading(hole.Tee)).Mul(yards)), hole.Pin))
			}
			for idx, cam := range cams {
				sc, err := view.Decode(project.Fit(project.Render(hole, cam, caps, 0), caps).Scene(), caps)
				if err != nil {
					t.Fatal(err)
				}
				sky, ground := 0, 0
				for at, class := range sc.Pix {
					above := sc.Kind != proto.SkMap && at/caps.W < sc.Horizon
					switch {
					case class == proto.CSky && !above:
						sky++
					case above && class >= proto.CRough && class <= proto.CWater:
						ground++
					}
				}
				if sky+ground > 0 {
					t.Errorf("%s hole %d scene %d (kind %d, horizon %d): %d pixels of sky under it, %d of ground over it",
						name, num+1, idx, sc.Kind, sc.Horizon, sky, ground)
				}
			}
		}
	}
}

// TestApple2gsShade: every line's palette is one there is, none is far
// from its neighbour's, and the fixed colours are fixed.
func TestApple2gsShade(t *testing.T) {
	for _, kind := range []int{proto.SkView, proto.SkPutt, proto.SkMap} {
		for horizon := -1; horizon < apple2gs.PicH; horizon++ {
			sh := apple2gs.NewShade(horizon, kind)
			for row, pal := range sh.Line {
				if int(pal) >= apple2gs.PicPals {
					t.Fatalf("horizon %d row %d: palette %d", horizon, row, pal)
				}
				if horizon > 20 && horizon < 120 && row > 0 && row != horizon && kind != proto.SkMap {
					if step := int(pal) - int(sh.Line[row-1]); step < -1 || step > 2 {
						t.Fatalf("horizon %d row %d: palette %d after %d", horizon, row, pal, sh.Line[row-1])
					}
				}
				for _, slot := range sh.Sky[row] {
					if slot > apple2gs.SkySlots || (slot == 0) != (kind == proto.SkMap || row >= horizon) && horizon < apple2gs.PicH-2 {
						t.Fatalf("horizon %d kind %d row %d: sky slot %d", horizon, kind, row, slot)
					}
				}
			}
			for idx := range sh.Pal {
				for slot, val := range apple2gs.Fixed {
					if sh.Pal[idx][slot] != val {
						t.Fatalf("palette %d slot %d: %03x", idx, slot, sh.Pal[idx][slot])
					}
				}
			}
		}
	}
}

// TestApple2gsThings: the golfer's and the gauge's pixels are the fixed
// slots, but the clear ones.
func TestApple2gsThings(t *testing.T) {
	good := func(val uint8) bool { _, ok := apple2gs.Fixed[int(val)]; return ok }
	for pose := 0; pose < ibmpc.Poses; pose++ {
		val, his := apple2gs.GolferPix(pose)
		for row := range val {
			for col := range val[row] {
				if his[row][col] && !good(val[row][col]) {
					t.Fatalf("pose %d: slot %d", pose, val[row][col])
				}
			}
		}
	}
	for zone := 0; zone < ibmpc.GaugeZones; zone++ {
		for kind := 0; kind < ibmpc.GaugeKinds; kind++ {
			for _, val := range apple2gs.GaugeRow(zone, kind) {
				if !good(val) {
					t.Fatalf("gauge %d %d: slot %d", zone, kind, val)
				}
			}
		}
	}
}
