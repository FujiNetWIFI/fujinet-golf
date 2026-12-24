package sim

import (
	"math"
	"testing"

	"fujigolf/internal/course"
)

func rect(k course.Kind, x0, y0, x1, y1 float64) course.Shape {
	return course.Shape{Kind: k, Pts: []course.Pt{{X: x0, Y: y0}, {X: x1, Y: y0}, {X: x1, Y: y1}, {X: x0, Y: y1}}}
}

func disc(k course.Kind, x, y, r float64) course.Shape {
	s := course.Shape{Kind: k, Smooth: true}
	for i := 0; i < 12; i++ {
		a := float64(i) * math.Pi / 6
		s.Pts = append(s.Pts, course.Pt{X: x + r*math.Sin(a), Y: y + r*math.Cos(a)})
	}
	return s
}

// testHole: a straight par 4. Fairway up the middle, a pond on the right,
// a bunker left of a round green.
func testHole() *course.Hole {
	h := &course.Hole{Par: 4, W: 200, L: 500, Tee: course.Pt{X: 100, Y: 20}, Pin: course.Pt{X: 100, Y: 450}}
	h.Shapes = []course.Shape{
		rect(course.Fairway, 60, 30, 140, 430),
		rect(course.Water, 150, 200, 190, 300),
		disc(course.Green, 100, 450, 16),
		disc(course.Sand, 70, 450, 8),
	}
	if err := h.Check(); err != nil {
		panic(err)
	}
	return h
}

func TestCarry(t *testing.T) {
	h := &course.Hole{Par: 4, W: 200, L: 500, Tee: course.Pt{X: 100, Y: 20}, Pin: course.Pt{X: 100, Y: 450}}
	h.Shapes = []course.Shape{rect(course.Fairway, 0, 0, 200, 500), disc(course.Green, 100, 450, 10)}
	h.Prepare()
	for c, cl := range Clubs[:Putter] {
		for _, p := range []float64{1, 0.75, 0.5, 0.25} {
			r := Shot(h, h.Tee, LieTee, Swing{Club: c, Power: p}, Cond{})
			if d := r.Carry - cl.Carry*p; math.Abs(d) > 1.5 {
				t.Errorf("%s at %.0f%%: carry %.1f, want %.1f", cl.Name, p*100, r.Carry, cl.Carry*p)
			}
		}
		r := Shot(h, h.Tee, LieTee, Swing{Club: c, Power: 1}, Cond{})
		run := r.Total - r.Carry
		if run < 0.3 || run > 45 {
			t.Errorf("%s runs %.1f yards on the fairway", cl.Name, run)
		}
		apex := float32(0)
		for _, s := range r.Track {
			apex = max(apex, s.Z)
		}
		t.Logf("%s: carry %.0f run %.1f apex %.0f time %.1fs", cl.Name, r.Carry, run, apex, r.Time)
	}
	// a longer club runs farther than a shorter one
	d := Shot(h, h.Tee, LieTee, Swing{Club: 0, Power: 1}, Cond{})
	w := Shot(h, h.Tee, LieTee, Swing{Club: Wedge, Power: 1}, Cond{})
	if d.Total-d.Carry <= w.Total-w.Carry {
		t.Errorf("driver runs %.1f, wedge %.1f", d.Total-d.Carry, w.Total-w.Carry)
	}
}

func TestGreenHolds(t *testing.T) {
	h := testHole()
	// a full pitching wedge from 115 yards out, on the fairway
	from := course.Pt{X: 100, Y: 450 - 115}
	r := Shot(h, from, LieFairway, Swing{Club: 10, Power: 1}, Cond{})
	if r.Kind != course.Green {
		t.Fatalf("wedge ended on %s at %v", r.Kind, r.End)
	}
	if run := r.Total - r.Carry; run > 8 {
		t.Errorf("wedge ran %.1f yards on the green", run)
	}
}

func TestWind(t *testing.T) {
	h := testHole()
	still := Shot(h, h.Tee, LieTee, Swing{Club: 4, Power: 1}, Cond{})
	tail := Shot(h, h.Tee, LieTee, Swing{Club: 4, Power: 1}, Cond{Wind: course.Pt{Y: 10 * MPH}})
	head := Shot(h, h.Tee, LieTee, Swing{Club: 4, Power: 1}, Cond{Wind: course.Pt{Y: -10 * MPH}})
	cross := Shot(h, h.Tee, LieTee, Swing{Club: 4, Power: 1}, Cond{Wind: course.Pt{X: 10 * MPH}})
	if !(tail.Carry > still.Carry+4 && head.Carry < still.Carry-4) {
		t.Errorf("carry: tail %.1f still %.1f head %.1f", tail.Carry, still.Carry, head.Carry)
	}
	if drift := cross.End.X - still.End.X; drift < 5 || drift > 30 {
		t.Errorf("a 10 mph crosswind moved a 4 iron %.1f yards", drift)
	}
	t.Logf("4I: still %.0f tail %.0f head %.0f, crosswind drift %.1f", still.Carry, tail.Carry, head.Carry, cross.End.X-still.End.X)
}

func TestSnap(t *testing.T) {
	h := &course.Hole{Par: 4, W: 400, L: 500, Tee: course.Pt{X: 200, Y: 20}, Pin: course.Pt{X: 200, Y: 450}}
	h.Shapes = []course.Shape{rect(course.Fairway, 0, 0, 400, 500), disc(course.Green, 200, 450, 10)}
	h.Prepare()
	at := func(club int, snap, power float64) float64 {
		return Shot(h, h.Tee, LieTee, Swing{Club: club, Power: power, Snap: snap}, Cond{}).End.X - 200
	}
	if x := at(0, 0, 1); math.Abs(x) > 0.01 {
		t.Errorf("a clean drive went %.2f off line", x)
	}
	slice, hook := at(0, 1, 1), at(0, -1, 1)
	if slice < 25 || slice > 90 || math.Abs(slice+hook) > 0.5 {
		t.Errorf("full slice %.1f, full hook %.1f", slice, hook)
	}
	small := at(0, 0.1, 1)
	if small < 1 || small > 10 {
		t.Errorf("a tenth of a mistime: %.1f yards", small)
	}
	if over := at(0, 0.1, 1.2); over < small*2 {
		t.Errorf("an overswing's mistake %.1f, a full swing's %.1f", over, small)
	}
	t.Logf("driver: slice %.1f, tenth %.1f; wedge slice %.1f", slice, small, at(Wedge, 1, 1))
}

func TestWater(t *testing.T) {
	h := testHole()
	// 5 iron from the tee, aimed at the pond's middle
	head := h.Tee.Heading(course.Pt{X: 170, Y: 250})
	club := 0
	for c, cl := range Clubs[:Putter] {
		if math.Abs(cl.Carry-h.Tee.Dist(course.Pt{X: 170, Y: 250})) < math.Abs(Clubs[club].Carry-h.Tee.Dist(course.Pt{X: 170, Y: 250})) {
			club = c
		}
	}
	r := Shot(h, h.Tee, LieTee, Swing{Club: club, Heading: head, Power: 1}, Cond{})
	if !r.Water {
		t.Fatalf("%s at the pond ended on %s at %v", Clubs[club].Name, r.Kind, r.End)
	}
	if k := h.At(r.Drop.X, r.Drop.Y); k == course.Water || k == course.Out || k == course.Sand {
		t.Errorf("dropped on %s", k)
	}
	if r.Drop.Dist(h.Tee) >= r.End.Dist(h.Tee) {
		t.Errorf("dropped at %v, beyond the splash at %v", r.Drop, r.End)
	}
	if r.Events[len(r.Events)-1].Kind != EvSplash {
		t.Errorf("last event %d", r.Events[len(r.Events)-1].Kind)
	}
}

func TestOut(t *testing.T) {
	h := testHole()
	r := Shot(h, h.Tee, LieTee, Swing{Club: 0, Heading: math.Pi / 2, Power: 1}, Cond{})
	if !r.Out {
		t.Fatalf("a drive at the fence ended on %s at %v", r.Kind, r.End)
	}
}

func TestSand(t *testing.T) {
	h := testHole()
	from := course.Pt{X: 70, Y: 450 - 90}
	r := Shot(h, from, LieFairway, Swing{Club: Wedge, Power: 1}, Cond{})
	if r.Kind != course.Sand {
		t.Fatalf("ended on %s at %v", r.Kind, r.End)
	}
	if run := r.Total - r.Carry; run > 1.5 {
		t.Errorf("ran %.1f yards in sand", run)
	}
	// out of the sand: the wedge loses little, a wood most
	bunker := course.Pt{X: 70, Y: 450}
	back := math.Pi
	var sw, wd float64
	for seed := uint64(1); seed <= 40; seed++ {
		sw += Shot(h, bunker, LieSand, Swing{Club: Wedge, Heading: back, Power: 1}, Cond{Seed: seed}).Carry
		wd += Shot(h, bunker, LieSand, Swing{Club: 0, Heading: back, Power: 1}, Cond{Seed: seed}).Carry
	}
	sw, wd = sw/40/Clubs[Wedge].Carry, wd/40/Clubs[0].Carry
	if sw < 0.8 || sw > 0.96 || wd > 0.6 {
		t.Errorf("from sand: wedge %.2f, driver %.2f of full carry", sw, wd)
	}
}

func TestTrees(t *testing.T) {
	h := testHole()
	// a row of tall round trees across the fairway, 60 yards out
	for x := 60.0; x <= 140; x += 6 {
		h.Trees = append(h.Trees, course.Tree{X: x, Y: 80, Kind: course.TreeRound, H: 16})
	}
	h.Prepare()
	stopped := 0
	for seed := uint64(1); seed <= 50; seed++ {
		r := Shot(h, h.Tee, LieTee, Swing{Club: 0, Power: 1}, Cond{Seed: seed})
		if r.Total < 200 {
			stopped++
		}
	}
	if stopped < 25 {
		t.Errorf("a wall of trees stopped %d drives of 50", stopped)
	}
	// a sand wedge goes over them
	for seed := uint64(1); seed <= 20; seed++ {
		r := Shot(h, h.Tee, LieTee, Swing{Club: Wedge, Power: 1}, Cond{Seed: seed})
		if math.Abs(r.Carry-90) > 2 {
			t.Fatalf("wedge over the trees carried %.1f", r.Carry)
		}
	}
	t.Logf("%d of 50 drives stopped by the trees", stopped)
}

func TestPutt(t *testing.T) {
	h := testHole()
	for _, d := range []float64{1, 3, 6, 10, 14} {
		from := course.Pt{X: 100, Y: 450 - d}
		// a little firm: the roll that would stop a foot and a half past
		r := Shot(h, from, LieGreen, Swing{Club: Putter, Power: (d + 0.5) / 20, PuttMax: 20}, Cond{})
		if !r.Holed {
			t.Errorf("a straight %v-yard putt missed: ended %v", d, r.End)
		}
		// far too hard: over the cup
		r = Shot(h, from, LieGreen, Swing{Club: Putter, Power: 1, PuttMax: d + 12}, Cond{})
		if r.Holed {
			t.Errorf("a %v-yard putt hit %.0f yards too hard dropped", d, 12.0)
		}
		// short
		r = Shot(h, from, LieGreen, Swing{Club: Putter, Power: 0.5, PuttMax: d}, Cond{})
		if r.Holed || math.Abs(r.Total-d/2) > 0.05 {
			t.Errorf("half a %v-yard putt rolled %.2f", d, r.Total)
		}
		// wide
		r = Shot(h, from, LieGreen, Swing{Club: Putter, Heading: 0.2, Power: (d + 0.5) / 20, PuttMax: 20}, Cond{})
		if r.Holed && d > 1 {
			t.Errorf("a %v-yard putt aimed 11 degrees wide dropped", d)
		}
	}
}

func TestSlope(t *testing.T) {
	h := testHole()
	h.Slope = &course.Slope{Dir: 90, Pct: 2} // falls to the right
	h.Prepare()
	from := course.Pt{X: 100, Y: 440}
	r := Shot(h, from, LieGreen, Swing{Club: Putter, Power: 1, PuttMax: 10.5}, Cond{})
	if r.Holed {
		t.Fatal("a putt straight at the cup across a 2% slope dropped")
	}
	if r.End.X <= 100.15 {
		t.Errorf("the putt broke %.2f yards right", r.End.X-100)
	}
	// aimed up the hill it drops
	holed := false
	for a := 0.0; a > -0.3 && !holed; a -= 0.005 {
		holed = Shot(h, from, LieGreen, Swing{Club: Putter, Heading: a, Power: 1, PuttMax: 10.8}, Cond{}).Holed
	}
	if !holed {
		t.Error("no aim up the hill holes the putt")
	}
	t.Logf("10-yard putt across 2%%: breaks %.2f yards", r.End.X-100)
}

func TestSame(t *testing.T) {
	h := testHole()
	h.Trees = append(h.Trees, course.Tree{X: 100, Y: 70, Kind: course.TreeRound, H: 18})
	h.Prepare()
	a := Shot(h, h.Tee, LieRough, Swing{Club: 0, Power: 1}, Cond{Seed: 7})
	b := Shot(h, h.Tee, LieRough, Swing{Club: 0, Power: 1}, Cond{Seed: 7})
	c := Trace(h, h.Tee, LieRough, Swing{Club: 0, Power: 1}, Cond{Seed: 7})
	if a.End != b.End || a.End != c.End || len(a.Track) != len(b.Track) || c.Track != nil {
		t.Errorf("the same swing: %v, %v, trace %v", a.End, b.End, c.End)
	}
}
