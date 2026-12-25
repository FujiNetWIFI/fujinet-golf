package zx

import "math/bits"

// What stands and moves on the picture. A cell of the screen is always made
// from nothing but the clean picture's cell and the things that are on it
// now, in one order: the pin, the aim mark, the golfer, the ball's shadow,
// the ball, the gauge. So nothing is ever "put back", and the order things
// moved in cannot show. The client does the same (src/zxspectrum/thing.asm).
//
// A cell has two colours. In a cell of one the other is free, and is the
// one that shows best on it (Mark). In a cell of two:
//
//   - the aim mark and the ball, which must be found, make it a cell of the
//     colour it mostly is (plain). The ball leaves the treeline against the
//     sky as it is.
//   - the pole, and the ball on that treeline, turn the pixels under them over:
//     they show in whichever colour they are not on. Among the rough's dots
//     that would be lost, so there the pole makes the cell plain too.

// Things is what is on the picture.
type Things struct {
	PinX, PinY, PinH int // its foot, its height in rows (0: none)
	Aim              int // the aim mark: quarter pixels (-1: none)
	AimRow           int
	Pose             int // the golfer's (-1: nobody)
	Seat             int // ...whose shirt he wears
	GolferX, GolferY int // the ball he stands to
	BallX, BallY     int // the ball: its left, its foot's row
	Size             int // 0-3 (0: hidden)
	Shadow           int // the row of its shadow (-1: none)
	Gauge            int // the rows filled (-1: no gauge)
	Mark             int // the falling mark's row above the line (NoMark: none)
}

// NoMark says the gauge has no falling mark.
const NoMark = -128

// None is a picture with nothing on it.
func None() Things {
	return Things{Aim: -1, Pose: -1, Shadow: -1, Gauge: -1, Mark: NoMark}
}

// plain makes a cell all of the colour it mostly is, for a thing in the
// colour that shows best on it.
func (square *Square) plain() {
	paper := square.ground(-1)
	square.Attr, square.Bits = Attr(Mark(paper), paper), [8]byte{}
}

// free does that to a cell with dots, or of green and black.
func (square *Square) free() {
	if square.Attr == RoughAttr || square.Attr == Attr(Green, Black) {
		square.plain()
	}
}

// solid says the cell is one colour, all of it paper.
func (square *Square) solid() bool { return square.Bits == [8]byte{} }

// skyline says the cell is sky and tree.
func (square *Square) skyline() bool {
	return square.Attr == Attr(Black, Cyan) || square.Attr == Attr(Cyan, Black)
}

// flip turns over pixels [left, left+wide) of the cell's line.
func (square *Square) flip(line, left, wide int) {
	for col := max(0, left); col < min(Cell, left+wide); col++ {
		square.Bits[line] ^= 0x80 >> col
	}
}

// ground is the colour a cell is mostly, for a thing in colour ink to stand
// on: not the thing's own.
func (square *Square) ground(ink int) int {
	if square.Attr == RoughAttr {
		return Green
	}
	set := 0
	for _, line := range square.Bits {
		set += bits.OnesCount8(line)
	}
	more, less := Paper(square.Attr), Ink(square.Attr)
	if set > 32 {
		more, less = less, more
	}
	if more == ink && set > 0 && set < 64 {
		return less
	}
	return more
}

// ---- the pin ----

// PinWide is the pole's width: a near one is two pixels.
func PinWide(high int) int {
	if high >= PinNear {
		return 2
	}
	return 1
}

// PinNear is the height a pin is near at.
const PinNear = 16

// FlagSize is the flag's rows, its top row that many pixels long: a third
// of the pole.
func FlagSize(high int) int { return min(8, max(2, high/3)) }

func (square *Square) pin(spot *Things, left, top int) {
	if spot.PinH <= 0 {
		return
	}
	high := min(spot.PinH, spot.PinY+1)
	wide, flag := PinWide(high), FlagSize(high)
	head := spot.PinY - high + 1
	// a cell the flag is in is red on its ground, its piece of the pole too
	var red [8]byte
	found := false
	for row := 0; row < flag; row++ {
		line := head + row - top
		from, long := spot.PinX+wide-left, flag-row
		if line < 0 || line >= Cell || from >= Cell || from+long <= 0 {
			continue
		}
		found = true
		for col := max(0, from); col < min(Cell, from+long); col++ {
			red[line] |= 0x80 >> col
		}
	}
	first, last := max(0, head-top), min(Cell-1, spot.PinY-top)
	if first > last {
		return
	}
	from := spot.PinX - left
	if !found {
		if from >= Cell || from+wide <= 0 {
			return
		}
		square.free()
		for line := first; line <= last; line++ {
			square.flip(line, from, wide)
		}
		return
	}
	square.Attr, square.Bits = Attr(Red, square.ground(Red)), red
	for line := first; line <= last; line++ {
		square.flip(line, from, wide)
	}
}

// ---- the aim mark ----

// AimArt is the mark, an arrow pointing up at where the shot is aimed:
// seven pixels wide, in one row of cells. Over the horizon it would be lost
// in the treeline.
var AimArt = [Cell]byte{0x10, 0x38, 0x7C, 0xFE, 0x38, 0x38, 0x38, 0x00}

// AimWide is its width.
const AimWide = 7

// AimLast is the lowest row of cells it may be in: over the golfer's.
const AimLast = 11

// AimAt is its left pixel and its row of cells: under the horizon's (or the
// cup's), and under the pin's foot. It is the same all through a scene.
func (spot *Things) AimAt() (left, cell int) {
	row := spot.AimRow
	if spot.PinH > 0 {
		row = max(row, spot.PinY)
	}
	return min(max(0, spot.Aim/4-AimWide/2), PicW-AimWide), min(row>>3+1, AimLast)
}

func (square *Square) aim(spot *Things, left, top int) {
	if spot.Aim < 0 {
		return
	}
	from, cell := spot.AimAt()
	from -= left
	if cell*Cell != top || from >= Cell || from+AimWide <= 0 {
		return
	}
	square.plain()
	for line, art := range AimArt {
		if from >= 0 {
			square.Bits[line] ^= art >> from
		} else {
			square.Bits[line] ^= art << -from
		}
	}
}

// ---- the ball ----

// Snug moves a thing `wide` pixels wide right to where one cell holds it
// all: a pixel or two, which nobody sees in a flight, and one cell changes
// its colours where two or four would.
func Snug(place, wide int) int {
	if over := place&7 + wide - Cell; over > 0 {
		return place + wide - over
	}
	return place
}

// BallSize is the ball's width and height at a size.
func BallSize(size int) (wide, high int) {
	switch {
	case size <= 1:
		return 2, 1
	case size == 2:
		return 2, 2
	}
	return 3, 3
}

// BallAt is where the ball is drawn: its left and its top.
func BallAt(col, row, size int) (left, top int) {
	wide, high := BallSize(size)
	if size >= 3 && col > 0 {
		col-- // (three wide: about its middle)
	}
	return Snug(col, wide), Snug(row-high+1, high)
}

// ShadowWide is the shadow's width; it is one row high.
const ShadowWide = 3

func (square *Square) ball(spot *Things, left, top int) {
	if spot.Size <= 0 {
		return
	}
	wide, high := BallSize(spot.Size)
	from, head := BallAt(spot.BallX, spot.BallY, spot.Size)
	inside := spot.BallX >= 0 && spot.BallX < PicW && spot.BallY >= 0 && spot.BallY < PicH &&
		from >= left && from < left+Cell && head >= top && head < top+Cell
	if spot.Shadow >= 0 && spot.Shadow < PicH && !inside {
		// black on whatever is there; the ball has the cell where both are
		if low := spot.Shadow - top; low >= 0 && low < Cell {
			if dark := Snug(spot.BallX, ShadowWide); dark >= left && dark < left+Cell && spot.BallX >= 0 {
				mask := byte(0xE0 >> (dark - left))
				if square.solid() && Paper(square.Attr) != Black {
					square.Attr = Attr(Black, Paper(square.Attr))
				}
				switch {
				case Ink(square.Attr) == Black:
					square.Bits[low] |= mask
				case Paper(square.Attr) == Black:
					square.Bits[low] &^= mask
				default:
					square.Bits[low] ^= mask
				}
			}
		}
	}
	if !inside {
		return
	}
	if !square.skyline() {
		square.plain()
	}
	for row := 0; row < high; row++ {
		square.flip(head-top+row, from-left, wide)
	}
}

// ---- the cell ----

// Compose is cell col, row of the picture with the things on it.
func (scr *Screen) Compose(col, row int, spot *Things) Square {
	square := scr.clean[row*Cols+col]
	left, top := col*Cell, row*Cell
	square.pin(spot, left, top)
	square.aim(spot, left, top)
	square.golfer(spot, col, row)
	square.ball(spot, left, top)
	square.gauge(spot, col, row)
	return square
}

// Show puts the things on the picture.
func (scr *Screen) Show(spot Things) {
	for row := 0; row < PicR; row++ {
		for col := 0; col < Cols; col++ {
			scr.put(col, row, scr.Compose(col, row, &spot))
		}
	}
}
