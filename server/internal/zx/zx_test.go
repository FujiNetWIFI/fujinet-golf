package zx

import (
	"math"
	"math/rand"
	"testing"

	"fujigolf/internal/proto"
)

// shown is the colour of a cell's pixel.
func shown(square Square, col, line int) int {
	if square.Bits[line]>>(7-col)&1 != 0 {
		return Ink(square.Attr)
	}
	return Paper(square.Attr)
}

// TestPairs: whatever two classes share a cell, each is shown in its own
// colour (the rough in green, or green with its dots), BRIGHT; and only a
// cell of rough alone has the rough's attribute.
func TestPairs(t *testing.T) {
	for one := uint8(0); one < proto.NClasses; one++ {
		for two := uint8(0); two < proto.NClasses; two++ {
			pix := make([]uint8, Cell*Cell)
			for idx := range pix {
				pix[idx] = one
				if idx%Cell+idx/Cell > 7 {
					pix[idx] = two
				}
			}
			square := SquareOf(pix, Cell, 0, 0)
			if square.Attr&Bright == 0 || square.Attr&0x80 != 0 {
				t.Errorf("classes %d and %d: attribute %02x", one, two, square.Attr)
			}
			if rough := one == proto.CRough && two == proto.CRough; rough != (square.Attr == RoughAttr) {
				t.Errorf("classes %d and %d: the rough's attribute: %v", one, two, square.Attr == RoughAttr)
			}
			for idx, class := range pix {
				hue := shown(square, idx%Cell, idx/Cell)
				dot := class == proto.CRough && Dots[idx/Cell&3]>>(7-idx%Cell)&1 != 0
				if hue != Colour[class] && !(dot && hue == Black) {
					t.Errorf("classes %d and %d: class %d in colour %d", one, two, class, hue)
				}
				// beside the fairway or a tree the rough keeps its dots
				if other := one + two - class; dot && (Colour[other] == Green || Colour[other] == Black) && hue != Black {
					t.Errorf("classes %d and %d: a dot of the rough's is missing", one, two)
				}
			}
		}
	}
}

// TestThings: a cell of one colour shows the ball, the pin and the aim mark
// in the colour that shows on it, a cell of two in one of its own, and a
// cell with nothing on it is the picture's.
func TestThings(t *testing.T) {
	rnd := rand.New(rand.NewSource(18))
	for round := 0; round < 400; round++ {
		pix := make([]uint8, PicW*PicH)
		for cell := 0; cell < PicR*Cols; cell++ {
			one, two := uint8(rnd.Intn(proto.NClasses)), uint8(rnd.Intn(proto.NClasses))
			if rnd.Intn(2) == 0 {
				two = one
			}
			for idx := 0; idx < Cell*Cell; idx++ {
				spot := (cell/Cols*Cell+idx/Cell)*PicW + cell%Cols*Cell + idx%Cell
				pix[spot] = one
				if rnd.Intn(3) == 0 {
					pix[spot] = two
				}
			}
		}
		scr := NewScreen()
		scr.Picture(pix)
		spot := None()
		scr.Show(spot)
		for idx, square := range scr.clean {
			if scr.At(idx%Cols, idx/Cols) != square {
				t.Fatalf("nothing on it: cell %d is not the picture's", idx)
			}
		}
		spot.BallX, spot.BallY, spot.Size = rnd.Intn(PicW-2), rnd.Intn(PicH), 1+rnd.Intn(3)
		left, top := BallAt(spot.BallX, spot.BallY, spot.Size)
		if left < 0 || top < 0 {
			continue
		}
		if near := left - spot.BallX; near < -1 || near > 2 {
			t.Fatalf("a ball at %d drawn at %d", spot.BallX, left)
		}
		scr.Show(spot)
		differ := 0
		for idx, square := range scr.clean {
			if scr.At(idx%Cols, idx/Cols) != square {
				differ++
				if idx != top/Cell*Cols+left/Cell {
					t.Fatalf("the ball at %d,%d is in cell %d", left, top, idx)
				}
			}
		}
		if differ != 1 {
			t.Fatalf("the ball is in %d cells", differ)
		}
		wide, high := BallSize(spot.Size)
		was, now := scr.clean[top/Cell*Cols+left/Cell], scr.At(left/Cell, top/Cell)
		for row := 0; row < high; row++ {
			for col := 0; col < wide; col++ {
				before, after := shown(was, left%Cell+col, top%Cell+row), shown(now, left%Cell+col, top%Cell+row)
				if !was.skyline() {
					before = Paper(now.Attr)
				}
				if before == after || before == Green && after != White {
					t.Fatalf("the ball cannot be seen at %d,%d: colour %d", left+col, top+row, after)
				}
			}
		}
	}
}

// TestAim: wherever it points, and whatever it is over, the mark is whole,
// in the colour that shows on each of its cells, and never over the pin.
func TestAim(t *testing.T) {
	rnd := rand.New(rand.NewSource(1982))
	pix := make([]uint8, PicW*PicH)
	for cell := 0; cell < PicR*Cols; cell++ {
		one, two := uint8(rnd.Intn(proto.NClasses)), uint8(rnd.Intn(proto.NClasses))
		for idx := 0; idx < Cell*Cell; idx++ {
			pix[(cell/Cols*Cell+idx/Cell)*PicW+cell%Cols*Cell+idx%Cell] = one
			if rnd.Intn(4) == 0 {
				pix[(cell/Cols*Cell+idx/Cell)*PicW+cell%Cols*Cell+idx%Cell] = two
			}
		}
	}
	scr := NewScreen()
	scr.Picture(pix)
	for quarter := 0; quarter < PicW*4; quarter += 3 {
		spot := None()
		spot.Aim, spot.AimRow = quarter, 48
		if quarter&1 != 0 {
			spot.PinX, spot.PinY, spot.PinH = quarter/4, 48+rnd.Intn(39), 1+rnd.Intn(40)
		}
		left, cell := spot.AimAt()
		if near := left + AimWide/2 - quarter/4; near < -3 || near > 3 {
			t.Fatalf("a mark for %d is about %d", quarter/4, left+AimWide/2)
		}
		if spot.PinH > 0 && cell*Cell <= spot.PinY {
			t.Fatalf("the pin's foot at %d, the mark in row %d", spot.PinY, cell)
		}
		for line, art := range AimArt {
			for col := 0; col < Cell; col++ {
				if left+col >= PicW {
					continue
				}
				square := scr.Compose((left+col)/Cell, cell, &spot)
				want := Paper(square.Attr)
				if art>>(7-col)&1 != 0 {
					want = Mark(want)
				}
				if col < AimWide && shown(square, (left+col)%Cell, line) != want {
					t.Fatalf("the mark at %d, its pixel %d,%d: colour %d", left, col, line, shown(square, (left+col)%Cell, line))
				}
			}
		}
	}
}

// TestGauge: each zone's cells end where it does, a filled gauge shows its
// ticks and lines as gaps, and the falling mark shows at every row.
func TestGauge(t *testing.T) {
	for rise := -GaugeLow; rise <= GaugeMax; rise++ {
		attr := GaugeAttr((GaugeZero - rise) / Cell)
		zone := Green
		switch {
		case rise <= 0:
			zone = Blue
		case rise > GaugeFull:
			zone = Red
		case (GaugeZero-rise)/Cell == GaugeHalf:
			zone = Yellow
		}
		if Ink(attr) != zone && Paper(attr) != zone {
			t.Errorf("row %d: attribute %02x", rise, attr)
		}
		for _, level := range []int{0, 40, GaugeMax} {
			if GaugeRow(rise, level, NoMark) == GaugeRow(rise, level, rise) && GaugeRow(rise, level, NoMark) != RowFull {
				t.Errorf("row %d of a gauge filled %d: its mark does not show", rise, level)
			}
		}
	}
	for ten := 1; ten < 10; ten++ {
		if ten == 5 {
			continue
		}
		found := false
		for rise := range ticks {
			// the row nearest the power: within half a row's worth of it
			power := float64(rise*rise*100) / (GaugeFull * GaugeFull)
			found = found || math.Abs(power-float64(ten*10)) <= float64(rise*100)/(GaugeFull*GaugeFull)
		}
		if !found {
			t.Errorf("no tick at %d%%", ten*10)
		}
	}
}

// TestGolfer: he is on his own cells, his shirt's colour is his seat's, and
// he can be seen on every ground.
func TestGolfer(t *testing.T) {
	for _, class := range []uint8{proto.CRough, proto.CFairway, proto.CGreen, proto.CSand} {
		pix := make([]uint8, PicW*PicH)
		for idx := range pix {
			pix[idx] = class
		}
		scr := NewScreen()
		scr.Picture(pix)
		for seat := 0; seat < 8; seat++ {
			for pose := 0; pose < GolferPoses; pose++ {
				spot := None()
				spot.Pose, spot.Seat, spot.GolferX, spot.GolferY = pose, seat, 127+seat&1, 121
				left, top := GolferAt(spot.GolferX, spot.GolferY)
				if left != 13 || top != 12 {
					t.Fatalf("he stands at %d,%d", left, top)
				}
				for row := 0; row < GolferRows; row++ {
					for col := 0; col < GolferCols; col++ {
						square := scr.Compose(left+col, top+row, &spot)
						if square == scr.clean[(top+row)*Cols+left+col] {
							continue
						}
						if Ink(square.Attr) == Paper(square.Attr) || Paper(square.Attr) != Colour[class] {
							t.Fatalf("class %d seat %d: attribute %02x", class, seat, square.Attr)
						}
						if hue, _ := Shirt(seat); row < ShirtRows && Ink(square.Attr) != hue && hue != Colour[class] {
							t.Fatalf("seat %d wears colour %d", seat, Ink(square.Attr))
						}
					}
				}
			}
		}
	}
}
