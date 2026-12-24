package intv_test

import (
	"testing"

	"fujigolf/courses"
	"fujigolf/internal/course"
	"fujigolf/internal/intv"
	"fujigolf/internal/project"
	"fujigolf/internal/view"
)

// TestWord: a display word paints the card's set bits in the colour in
// front and the rest in the colour behind, for every pair of them.
func TestWord(t *testing.T) {
	for back := uint8(0); back < 16; back++ {
		for front := uint8(0); front < 8; front++ {
			scr := intv.NewScreen()
			scr.Gram[intv.GramPool] = [8]byte{0xF0, 0xF0, 0xF0, 0xF0, 0x0F, 0x0F, 0x0F, 0x0F}
			scr.Card(0, 0, intv.GramPool, front, back)
			pix := scr.Pixels(nil)
			if pix[0] != front || pix[7] != back || pix[15*160] != back || pix[15*160+7] != front {
				t.Fatalf("front %d back %d: %d %d %d %d", front, back, pix[0], pix[7], pix[15*160], pix[15*160+7])
			}
			if flat := intv.Flat(scr.Backtab[0]); flat != intv.Word(0, false, front, back) {
				t.Fatalf("flat: %04x", flat)
			}
		}
	}
}

// TestGram: what moves and the gauge do not run into the pool, a MOB of
// sixteen rows begins on an even card, and the pool ends where GRAM does.
func TestGram(t *testing.T) {
	if intv.GramGolfer&1 != 0 || intv.GramPole&1 != 0 {
		t.Error("a sixteen-row MOB's cards begin on an odd one")
	}
	if intv.GramGauge+intv.PicRows > intv.GramPool || intv.GramPool+intv.PoolCards != intv.GramCards {
		t.Errorf("the gauge ends at %d, the pool is %d..%d of %d", intv.GramGauge+intv.PicRows, intv.GramPool,
			intv.GramPool+intv.PoolCards, intv.GramCards)
	}
	if caps := project.Presets["intv"]; caps.Cards() != intv.PoolCards || caps.Fg != intv.FgMask() || caps.W != intv.PicW || caps.H != intv.PicH {
		t.Errorf("the preset: %+v", caps)
	}
	for class, colour := range intv.Class {
		if (colour < 8) != (intv.FgMask()&(1<<class) != 0) {
			t.Errorf("class %d", class)
		}
	}
}

func cameras(h *course.Hole, caps project.Caps) []*project.Camera {
	mid := h.Tee.Add(h.Pin.Sub(h.Tee).Mul(0.6))
	near := h.Pin.Add(course.Dir(h.Pin.Heading(h.Tee)).Mul(40))
	return []*project.Camera{
		project.View(caps, h.Tee, h.Tee.Heading(h.Pin)),
		project.View(caps, mid, mid.Heading(h.Pin)+0.3),
		project.View(caps, near, near.Heading(h.Pin)),
		project.View(caps, h.Pin, 2.5),
		project.Putt(caps, h.Pin.Add(course.Pt{X: 6, Y: -3}), h.Pin),
		project.Putt(caps, h.Pin.Add(course.Pt{X: -0.4, Y: 0.5}), h.Pin),
		project.Map(caps, h),
	}
}

// TestPictures: every view of the built-in courses, as the bytes the
// client is sent, becomes display words and GRAM cards that paint the
// picture the server fitted, class for class in the classes' colours; no
// pattern's set bits are a pastel; and the pin's MOBs stay on the picture.
func TestPictures(t *testing.T) {
	caps := project.Presets["intv"]
	views, most, pairs := 0, 0, 0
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
			for _, cam := range cameras(hole, caps) {
				fit := project.Fit(project.Render(hole, cam, caps, hole.Tee.Heading(hole.Pin)), caps)
				scene, err := view.Decode(fit.Scene(), caps)
				if err != nil {
					t.Fatal(err)
				}
				cells := make([]intv.Cell, len(scene.Cells))
				for idx, cell := range scene.Cells {
					cells[idx] = intv.Cell{Card: cell.Card, Front: cell.Fg, Back: cell.Bg}
					if cell.Card != 0 {
						if intv.Class[cell.Fg] > 7 {
							t.Fatalf("%s hole %d: a pattern's set bits are class %d", name, num+1, cell.Fg)
						}
						if intv.Class[cell.Fg] == intv.Class[cell.Bg] {
							pairs++
						}
					}
				}
				scr := intv.NewScreen()
				if err := scr.Picture(scene.Pats, cells); err != nil {
					t.Fatalf("%s hole %d: %v", name, num+1, err)
				}
				pix := scr.Pixels(nil)
				for spot, class := range fit.Pix {
					col, row := spot%caps.W, spot/caps.W+intv.PicRow*8
					if got := pix[row*2*caps.W+col]; got != intv.Class[class] {
						t.Fatalf("%s hole %d: pixel %d,%d is colour %d, class %d is %d", name, num+1, col, row, got, class, intv.Class[class])
					}
				}
				scr.Pin(scene.PinX, scene.PinY, scene.PinH)
				for _, mob := range []int{intv.MobPole, intv.MobFlag} {
					if top := int(scr.Mobs[mob].YReg & 0x7F); scene.PinH > 0 && top < (intv.PicRow+1)*8 {
						t.Fatalf("%s hole %d: the pin's MOB %d begins at %d", name, num+1, mob, top)
					}
				}
				views++
				most = max(most, len(scene.Pats)/8)
			}
		}
	}
	t.Logf("%d views, at most %d cards, %d pattern cells of two classes of one colour", views, most, pairs)
}

// TestPinShape: a pole of any height at any row is drawn no taller than
// its row allows and within a row of its picture's of the height asked.
func TestPinShape(t *testing.T) {
	for foot := 0; foot < intv.PicH; foot++ {
		for tall := 1; tall <= foot+1; tall++ {
			size, lit, shown := intv.PinShape(foot, tall)
			each := []int{1, 1, 2, 4}[size>>8&3]
			if lit < 1 || shown != lit*each || shown > foot+1 || shown-tall >= each || tall-shown >= each && tall <= 64 {
				t.Fatalf("a pin %d tall on row %d: size %04x, %d lit, %d shown", tall, foot, size, lit, shown)
			}
		}
	}
}

// TestGauge: the zones meet where cards do, the ticks are each on a row of
// their own, and a fill shows what the empty gauge draws as gaps.
func TestGauge(t *testing.T) {
	if intv.GaugeRow(0) != intv.GaugeLine || intv.GaugeLine%8 != 7 || intv.GaugeRow(intv.GaugeFull)%8 != 0 ||
		intv.GaugeRow(-intv.GaugeLow) != intv.PicH-1 || intv.GaugeRow(intv.GaugeMax) != intv.GaugeTop {
		t.Errorf("the line on row %d, 100%% on %d, the foot on %d, the top on %d", intv.GaugeRow(0),
			intv.GaugeRow(intv.GaugeFull), intv.GaugeRow(-intv.GaugeLow), intv.GaugeRow(intv.GaugeMax))
	}
	last := intv.GaugeLine
	for _, tick := range intv.GaugeTicks {
		row := intv.GaugeRow(tick)
		if row >= last || intv.GaugeEmpty(row) == 0x81 {
			t.Errorf("the tick at %d is on row %d (the one before on %d)", tick, row, last)
		}
		last = row
	}
	for level := 0; level <= intv.GaugeMax; level++ {
		for row := 0; row < intv.PicH; row++ {
			empty, now := intv.GaugeEmpty(row), intv.GaugeByte(row, level)
			in := level > 0 && row >= intv.GaugeRow(level) && row < intv.GaugeLine
			if !in && now != empty || in && now != 0x81 && now != 0xFF || in && (now == 0xFF) != (empty == 0x81) {
				t.Fatalf("level %d row %d: empty %02x, now %02x", level, row, empty, now)
			}
		}
	}
	if intv.GaugeColour(0) != intv.Red || intv.GaugeColour(1) != intv.Green || intv.GaugeColour(7) != intv.Green || intv.GaugeColour(8) != intv.Blue {
		t.Error("the zones' colours")
	}
}

// TestGolfer: every pose stands on the row of his feet, and the eight
// arrows are eight different cards.
func TestGolfer(t *testing.T) {
	for pose := 0; pose < intv.GolferPoses; pose++ {
		rows := intv.Golfer(pose)
		if rows[intv.GolferFeet] == 0 || rows[intv.GolferRows-1] != 0 {
			t.Errorf("pose %d: his feet's row %04x, the last %04x", pose, rows[intv.GolferFeet], rows[intv.GolferRows-1])
		}
	}
	seen := map[[8]byte]bool{}
	for dir := 0; dir < 8; dir++ {
		seen[intv.Arrow(dir)] = true
	}
	if len(seen) != 8 || seen[[8]byte{}] {
		t.Errorf("%d arrows", len(seen))
	}
	if left, top := intv.GolferAt(80, 72); left != 64 || top != 72-intv.GolferFeet {
		t.Errorf("he stands at %d,%d", left, top)
	}
}
