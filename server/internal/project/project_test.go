package project_test

import (
	"math"
	"sort"
	"testing"

	"fujigolf/courses"
	"fujigolf/internal/course"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

func load(t testing.TB, name string) *course.Course {
	b, err := courses.FS.ReadFile(name + ".json")
	if err != nil {
		t.Fatal(err)
	}
	c, err := course.Parse(b)
	if err != nil {
		t.Fatal(err)
	}
	return c
}

func presets() []string {
	var names []string
	for n := range project.Presets {
		names = append(names, n)
	}
	sort.Strings(names)
	return names
}

// cameras: the views a game shows of a hole.
func cameras(h *course.Hole, cp project.Caps) []*project.Camera {
	mid := h.Tee.Add(h.Pin.Sub(h.Tee).Mul(0.6))
	near := h.Pin.Add(course.Dir(h.Pin.Heading(h.Tee)).Mul(40))
	return []*project.Camera{
		project.View(cp, h.Tee, h.Tee.Heading(h.Pin)),
		project.View(cp, mid, mid.Heading(h.Pin)+0.3),
		project.View(cp, near, near.Heading(h.Pin)),
		project.View(cp, h.Pin, 2.5),
		project.Putt(cp, h.Pin.Add(course.Pt{X: 6, Y: -3}), h.Pin),
		project.Putt(cp, h.Pin.Add(course.Pt{X: -0.4, Y: 0.5}), h.Pin),
		project.Map(cp, h),
	}
}

// TestScenes: for every preset, the bytes a client is sent decode to the
// picture the server fitted, and the picture obeys the client's display.
func TestScenes(t *testing.T) {
	c := load(t, "sio-springs")
	for _, name := range presets() {
		cp := project.Presets[name]
		if err := cp.Check(); err != nil {
			t.Fatalf("%s: %v", name, err)
		}
		worst := 0
		for hi := range c.Holes {
			h := &c.Holes[hi]
			for ci, cam := range cameras(h, cp) {
				fit := project.Fit(project.Render(h, cam, cp, h.Tee.Heading(h.Pin)), cp)
				b := fit.Scene()
				worst = max(worst, len(b))
				sc, err := view.Decode(b, cp)
				if err != nil {
					t.Fatalf("%s hole %d camera %d: %v", name, hi+1, ci, err)
				}
				for i := range sc.Pix {
					if sc.Pix[i] != fit.Pix[i] {
						t.Fatalf("%s hole %d camera %d: pixel %d,%d is %d, fitted %d", name, hi+1, ci, i%cp.W, i/cp.W, sc.Pix[i], fit.Pix[i])
					}
				}
				obeys(t, name, cp, fit, sc)
			}
		}
		t.Logf("%s: largest scene %d bytes", name, worst)
	}
}

func obeys(t *testing.T, name string, cp project.Caps, fit *project.Fitted, sc *view.Scene) {
	t.Helper()
	switch cp.Family {
	case proto.FamLine:
		if len(sc.Bands) > cp.Bands() || sc.Bands[0].Row != 0 {
			t.Fatalf("%s: %d bands, the first at row %d", name, len(sc.Bands), sc.Bands[0].Row)
		}
		for i := 1; i < len(sc.Bands); i++ {
			if sc.Bands[i].Row-sc.Bands[i-1].Row < cp.Gap() {
				t.Fatalf("%s: bands at rows %d and %d", name, sc.Bands[i-1].Row, sc.Bands[i].Row)
			}
		}
		for y := 0; y < cp.H; y++ {
			seen := 0
			for x := 0; x < cp.W; x++ {
				seen |= 1 << sc.Pix[y*cp.W+x]
			}
			if n := popcount(seen); n > cp.Inks() {
				t.Fatalf("%s: row %d has %d classes", name, y, n)
			}
		}
	case proto.FamSplit:
		splitObeys(t, name, cp, sc)
	case proto.FamVdc:
		vdcObeys(t, name, cp, sc)
	case proto.FamCell, proto.FamCard:
		cw, ch := cp.CellW(), cp.CellH()
		for cy := 0; cy < cp.H; cy += ch {
			for cx := 0; cx < cp.W; cx += cw {
				seen := 0
				for y := cy; y < cy+ch; y++ {
					for x := cx; x < cx+cw; x++ {
						seen |= 1 << sc.Pix[y*cp.W+x]
					}
				}
				if popcount(seen) > 2 {
					t.Fatalf("%s: cell %d,%d has %d classes", name, cx/cw, cy/ch, popcount(seen))
				}
			}
		}
		if cp.Family == proto.FamCard {
			if len(fit.Cards) > cp.Cards() {
				t.Fatalf("%s: %d cards", name, len(fit.Cards))
			}
			for _, c := range fit.Cells {
				if c.Card > 0 && cp.Fg != 0 && cp.Fg&(1<<c.Fg) == 0 {
					t.Fatalf("%s: class %d is a card's foreground", name, c.Fg)
				}
			}
		}
	case proto.FamPal:
		cw, ch := cp.CellW(), cp.CellH()
		for cy := 0; cy < cp.H; cy += ch {
			for cx := 0; cx < cp.W; cx += cw {
				seen := 0
				for y := cy; y < cy+ch; y++ {
					for x := cx; x < cx+cw; x++ {
						seen |= 1 << sc.Pix[y*cp.W+x]
					}
				}
				if seen&^cp.Fg != 0 && seen&^cp.Fg2 != 0 {
					t.Fatalf("%s: cell %d,%d holds classes %b: neither half (%b, %b) shows them all", name, cx/cw, cy/ch, seen, cp.Fg, cp.Fg2)
				}
			}
		}
	}
}

// TestHelloPal: a palette family's HELLO is two bytes longer, and says
// each half's classes; without them it is refused.
func TestHelloPal(t *testing.T) {
	cp := project.Presets["a2hgr"]
	if cp.HelloLen() != proto.HelloLenPal || project.Presets["atari"].HelloLen() != proto.HelloLen {
		t.Fatalf("hello lengths %d and %d", cp.HelloLen(), project.Presets["atari"].HelloLen())
	}
	p := make([]byte, cp.HelloLen())
	cp.Hello(p)
	got, err := project.ParseHello(p)
	if err != nil || got != cp {
		t.Fatalf("read back %+v (%v), sent %+v", got, err, cp)
	}
	if cp.Fg&cp.Fg2 == 0 || cp.Fg == cp.Fg2 {
		t.Fatalf("halves %b and %b: some class must be in both, and some in one", cp.Fg, cp.Fg2)
	}
	if _, err := project.ParseHello(p[:proto.HelloLen]); err == nil {
		t.Fatal("a palette family with one half was let in")
	}
	// the outline: where the halves met, the pixels are a class both show
	c := load(t, "sio-springs")
	h := &c.Holes[1]
	fit := project.Fit(project.Render(h, project.View(cp, h.Tee, h.Tee.Heading(h.Pin)), cp, h.Tee.Heading(h.Pin)), cp)
	raw := project.Render(h, project.View(cp, h.Tee, h.Tee.Heading(h.Pin)), cp, h.Tee.Heading(h.Pin))
	changed := 0
	for i, v := range fit.Pix {
		if v == raw.Pix[i] {
			continue
		}
		changed++
		if 1<<v&cp.Fg&cp.Fg2 == 0 {
			t.Fatalf("pixel %d,%d became class %d, which only one half shows", i%cp.W, i/cp.W, v)
		}
	}
	if changed == 0 || changed > cp.W*cp.H/20 {
		t.Fatalf("%d pixels outlined of %d", changed, cp.W*cp.H)
	}
	t.Logf("%d pixels outlined of %d", changed, cp.W*cp.H)
}

func popcount(v int) int {
	n := 0
	for ; v != 0; v &= v - 1 {
		n++
	}
	return n
}

// TestScripts: a client playing a shot's script shows the ball within a
// pixel of where it truly is on every frame, and ends where the ball lies.
func TestScripts(t *testing.T) {
	c := load(t, "sio-springs")
	for _, name := range presets() {
		cp := project.Presets[name]
		bytes, shots, worst := 0, 0, 0.0
		for hi := range c.Holes[:6] {
			h := &c.Holes[hi]
			head := h.Tee.Heading(h.Pin)
			type try struct {
				from  course.Pt
				lie   sim.Lie
				sw    sim.Swing
				putt  bool
				heads float64
			}
			green := h.Pin.Add(course.Pt{X: 5, Y: -4})
			tries := []try{
				{h.Tee, sim.LieTee, sim.Swing{Club: 0, Heading: head, Power: 1}, false, head},
				{h.Tee, sim.LieTee, sim.Swing{Club: 0, Heading: head, Power: 1, Snap: 0.8}, false, head},
				{h.Tee, sim.LieTee, sim.Swing{Club: 11, Heading: head + 0.4, Power: 0.9}, false, head},
				{h.Tee, sim.LieTee, sim.Swing{Club: 6, Heading: head - 0.2, Power: 0.5, Snap: -0.5}, false, head},
				{green, sim.LieGreen, sim.Swing{Club: sim.Putter, Heading: green.Heading(h.Pin), Power: 0.7, PuttMax: 10}, true, 0},
				{green, sim.LieGreen, sim.Swing{Club: sim.Putter, Heading: green.Heading(h.Pin) + 0.2, Power: 1, PuttMax: 20}, true, 0},
			}
			for ti, tr := range tries {
				res := sim.Shot(h, tr.from, tr.lie, tr.sw, sim.Cond{Seed: uint64(ti + 1), Wind: course.Pt{X: 3, Y: -2}})
				cam := project.View(cp, tr.from, tr.heads)
				if tr.putt {
					cam = project.Putt(cp, tr.from, h.Pin)
				}
				pic := project.Render(h, cam, cp, head)
				segs := project.Script(pic, res, cp, tr.putt)
				for _, s := range segs {
					if len(s) > cp.Buf {
						t.Fatalf("%s: a %d-byte segment for a %d-byte buffer", name, len(s), cp.Buf)
					}
					bytes += len(s)
				}
				shots++
				got, err := view.Play(segs)
				if err != nil {
					t.Fatalf("%s hole %d shot %d: %v", name, hi+1, ti, err)
				}
				want := project.Truth(pic, res, cp)
				tail := int(0.6 * float64(cp.Hz))
				if len(got) != len(want)+tail {
					t.Fatalf("%s hole %d shot %d: %d frames played, %d true + %d", name, hi+1, ti, len(got), len(want), tail)
				}
				for i, w := range want {
					g := got[i]
					if (g.Size == 0) != w.Hidden || g.Shadow != w.Shadow {
						t.Fatalf("%s hole %d shot %d frame %d: shown %v/%v, truly hidden %v shadow %v", name, hi+1, ti, i, g.Size, g.Shadow, w.Hidden, w.Shadow)
					}
					if !w.Hidden {
						d := math.Max(math.Abs(float64(g.X)+0.5-w.X), math.Abs(float64(g.Y)+0.5-w.Y))
						worst = math.Max(worst, d)
						if d > 1.3 {
							t.Fatalf("%s hole %d shot %d frame %d: ball at %d,%d, truly %.1f,%.1f", name, hi+1, ti, i, g.X, g.Y, w.X, w.Y)
						}
					}
					if w.Shadow && math.Abs(float64(g.SY)+0.5-w.SY) > 1.3 {
						t.Fatalf("%s hole %d shot %d frame %d: shadow at row %d, truly %.1f", name, hi+1, ti, i, g.SY, w.SY)
					}
					if g.X < 0 || g.X >= cp.W || g.Y < 0 || g.Y >= cp.H {
						t.Fatalf("%s: frame %d is off the picture at %d,%d", name, i, g.X, g.Y)
					}
				}
			}
		}
		t.Logf("%s: %d bytes a shot, worst %.2f px off", name, bytes/shots, worst)
	}
}

// TestAim: the aim mark's place and the heading it stands for are each
// other's inverse, in a view and on the green.
func TestAim(t *testing.T) {
	c := load(t, "sio-springs")
	h := &c.Holes[0]
	cp := project.Presets["atari"]
	for _, cam := range []*project.Camera{
		project.View(cp, h.Tee, h.Tee.Heading(h.Pin)+0.1),
		project.Putt(cp, h.Pin.Add(course.Pt{X: 3, Y: -5}), h.Pin),
	} {
		for x := 4.0; x < float64(cp.W); x += 7.25 {
			head := cam.AimHeading(x, h.Pin)
			if back := cam.AimX(head, h.Pin); math.Abs(back-x) > 0.01 {
				t.Errorf("kind %d: x %.2f -> heading %.4f -> x %.2f", cam.Kind, x, head, back)
			}
		}
	}
	// the mark over the pin sends the ball at the pin
	cam := project.Putt(cp, h.Pin.Add(course.Pt{X: 3, Y: -5}), h.Pin)
	sx, _, _, _ := cam.Project(h.Pin.X, h.Pin.Y, 0)
	if d := cam.AimHeading(sx, h.Pin) - cam.Ball.Heading(h.Pin); math.Abs(d) > 1e-6 {
		t.Errorf("the mark on the cup aims %.5f off it", d)
	}
}
