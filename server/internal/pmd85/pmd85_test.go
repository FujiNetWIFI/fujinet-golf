package pmd85

import (
	"math/bits"
	"math/rand"
	"testing"

	"fujigolf/internal/proto"
)

// TestFills: no row of a class that has dots is empty but the water's (a far
// strip one row high would vanish: water keeps its even rows, and has the
// other hue in colour), and a monitor of one colour never blinks.
func TestFills(t *testing.T) {
	for _, mode := range Modes {
		for class, fill := range mode.Fills {
			for line, row := range fill.Dots {
				if row&Attr != 0 {
					t.Errorf("%s: class %d has an attribute in its dots", mode.Name, class)
				}
				if row|fill.Dots[line^1] == 0 && !fill.black() {
					t.Errorf("%s: class %d shows nothing on lines %d and %d", mode.Name, class, line, line^1)
				}
			}
			if mode.Signal == OneColour && (fill.Hue[0]|fill.Hue[1])&0x80 != 0 {
				t.Errorf("%s: class %d blinks", mode.Name, class)
			}
		}
	}
}

// TestPairs: a cell two classes share has the hue of the one with more lit
// dots on a line, except that the green and the sand keep theirs beside
// anything else; black has none to give; and each class has its own dots.
func TestPairs(t *testing.T) {
	always := func(class uint8) bool { return class == proto.CGreen || class == proto.CSand }
	for _, mode := range Modes {
		lit := func(class uint8, count int) (sum int) {
			for _, row := range mode.Fills[class].Dots {
				sum += count * bits.OnesCount8(row)
			}
			return
		}
		for pair := 0; pair < proto.NClasses*proto.NClasses; pair++ {
			one, two := uint8(pair/proto.NClasses), uint8(pair%proto.NClasses)
			for count := 1; count < CellW; count++ { // class one's dots, then two's
				pix := make([]uint8, PicW*PicH)
				for idx := range pix {
					if pix[idx] = two; idx%CellW < count {
						pix[idx] = one
					}
				}
				scr := NewScreen(mode)
				scr.Picture(pix)
				got := Hue{scr.Byte[PicY][7] & Attr, scr.Byte[PicY+1][7] & Attr}
				first, second := mode.Fills[one], mode.Fills[two]
				var want Hue
				switch mine, other := lit(one, count), lit(two, CellW-count); {
				case first.black() && second.black():
					want = Green
				case second.black(), !first.black() && always(one) && !always(two):
					want = first.Hue
				case first.black(), always(two) && !always(one):
					want = second.Hue
				case always(one) || mine-other < 12 && other-mine < 12: // about as many: either's
					if want = first.Hue; got == second.Hue {
						want = got
					}
				case mine > other:
					want = first.Hue
				default:
					want = second.Hue
				}
				if got != want {
					t.Errorf("%s: %d dots of class %d beside class %d: hue %02x, not %02x", mode.Name, count, one, two, got, want)
				}
				for idx, class := range pix[:PicW*8] {
					line, dot := idx/PicW, idx%PicW%CellW
					if (scr.Byte[PicY+line][idx%PicW/CellW]^mode.Fills[class].Dots[line&3])>>dot&1 != 0 {
						t.Fatalf("%s: class %d: dot %d of line %d", mode.Name, class, dot, line)
					}
				}
			}
		}
	}
}

// TestThings: what stands anywhere, in or half out of the picture, leaves
// every cell one of the mode's hues whole, and the words' lines alone; and
// the ball is always lit, with black beside it.
func TestThings(t *testing.T) {
	rnd := rand.New(rand.NewSource(85))
	for round := 0; round < 400; round++ {
		mode := Modes[round%len(Modes)]
		hues := map[Hue]bool{mode.Flag: true}
		for _, fill := range mode.Fills {
			hues[fill.Hue] = true
		}
		for _, hue := range mode.Zones {
			hues[hue] = true
		}
		pix := make([]uint8, PicW*PicH)
		for top := 0; top < PicH; top += 16 {
			class := uint8(rnd.Intn(proto.NClasses))
			for idx := top * PicW; idx < (top+16)*PicW; idx++ {
				pix[idx] = class
			}
		}
		scr := NewScreen(mode)
		scr.Picture(pix)
		at := None()
		at.PinX, at.PinY, at.PinH = rnd.Intn(PicW), rnd.Intn(PicH), rnd.Intn(PicH+40)
		at.Aim, at.AimRow = rnd.Intn(PicW*4), rnd.Intn(PicH)
		at.Pose, at.GolferX, at.GolferY = rnd.Intn(GolferPoses), rnd.Intn(PicW), rnd.Intn(PicH)
		if round&1 != 0 {
			at.Gauge, at.Mark = rnd.Intn(GaugeMax+1), rnd.Intn(GaugeMax+GaugeLow)-GaugeLow
		}
		at.BallX, at.BallY, at.Size, at.Shadow = 24+rnd.Intn(PicW-32), 5+rnd.Intn(PicH-6), 1+rnd.Intn(3), rnd.Intn(PicH)
		scr.Show(at)
		for line := 0; line < High; line += CellH {
			for col := 0; col < Cols; col++ {
				over, under := scr.Byte[line][col], scr.Byte[line+1][col]
				if line < PicY || line >= PicY+PicH {
					if over|under != 0 {
						t.Fatalf("something at line %d, outside the picture", line)
					}
				} else if !hues[Hue{over & Attr, under & Attr}] {
					t.Fatalf("%s: a cell of attributes %02x %02x", mode.Name, over, under)
				}
			}
		}
		left, top, art := BallAt(at.BallX, at.BallY, at.Size)
		wide, high := len(art[1])-2, len(art)-2
		if left < at.BallX-1 || left > at.BallX || top+high-1 != at.BallY {
			t.Fatalf("a ball of size %d at %d,%d drawn at %d,%d", at.Size, at.BallX, at.BallY, left, top)
		}
		for row := top; row < top+high; row++ {
			for col := left - 1; col <= left+wide; col++ {
				lit := scr.Byte[PicY+row][col/CellW]>>(col%CellW)&1 != 0
				if lit != (col >= left && col < left+wide) {
					t.Fatalf("the ball at %d,%d: dot %d,%d", left, top, col, row)
				}
			}
		}
	}
}
