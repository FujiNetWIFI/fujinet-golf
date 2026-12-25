// Package osi is the Ohio Scientific Challenger 1P's screen as FujiNet
// Golf's client makes it (src/osic1p): characters of the machine's ROM (it
// has no bitmap and no characters of its own), in the 630 board's colours
// when there is one, on either of its two screens.
//
// The picture is the server's card family with small cells: a cell is one
// class, or two, and a character stands for its few pixels: the ROM's
// quarters and slopes for two pixels by two, its fills from the top and
// the bottom for a column of eight.
//
// The 630 gives a cell one hue: its character's set dots bright, the rest
// a dim shade of the same, or the other way round (Invert). Hue 0 is white
// on black. So a hue is two flat fills, and where two classes meet in a
// cell only one of them can have its own colour, unless they are the
// bright and the dim of one hue.
package osi

import (
	"math/bits"

	"fujigolf/internal/proto"
)

// Glyph codes used by name.
const (
	Blank   = 0x20
	Full    = 0xA1
	Checker = 0xBB
)

// The 630's colour nibble: a hue (red 2, green 4, blue 8, together) and
// the invert bit.
const (
	Plain  = 0
	Invert = 1
	Red    = 2
	Green  = 4
	Yellow = 6
	Blue   = 8
	Violet = 10
	Cyan   = 12
	White  = 14
)

// Cell is a character of the screen and its colour memory's nibble (on a
// machine with no 630 always Plain).
type Cell struct{ Glyph, Hue uint8 }

// Shape is one of the screens the picture can be made for.
type Shape struct {
	Name           string
	Cols, Rows     int // the screen's characters
	PicRow, PicRws int // the picture's first row and how many
	CellW, CellH   int // a character's pixels
	Par            int // a pixel's width over its height, 64ths
}

func (sh *Shape) PicW() int { return sh.Cols * sh.CellW }
func (sh *Shape) PicH() int { return sh.PicRws * sh.CellH }

// The shapes. A character of the 24x24 screen is 4/3 as wide as it is
// tall on a 4:3 tube, one of the 48x12's a third.
var (
	Small = Shape{Name: "24", Cols: 24, Rows: 24, PicRow: 1, PicRws: 19, CellW: 2, CellH: 2, Par: 85}
	Tall  = Shape{Name: "48", Cols: 48, Rows: 12, PicRow: 1, PicRws: 9, CellW: 1, CellH: 8, Par: 171}
)

var Shapes = []*Shape{&Small, &Tall}

// ShapeNamed finds a shape (nil: none).
func ShapeNamed(name string) *Shape {
	for _, shape := range Shapes {
		if shape.Name == name {
			return shape
		}
	}
	return nil
}

// blocks is the ROM's characters that are areas: the lines and fills, the
// quarters and halves and the slopes, with their dots (a row a byte, the
// left dot high). They are plain geometry, so they are made here and the
// ROM itself stays out of the repository; a test holds them to it.
var blocks = func() map[uint8][8]uint8 {
	set := map[uint8][8]uint8{Blank: {}, Full: fill(0, 8, 0xFF)}
	for rows := 1; rows < 8; rows++ { // from the bottom, from the top
		set[[8]uint8{0, 0x80, 0x90, 0x96, 0x9A, 0x9E, 0x9F, 0xA0}[rows]] = fill(8-rows, 8, 0xFF)
		set[[8]uint8{0, 0x87, 0x91, 0x97, 0x9B, 0xA2, 0xA3, 0xA4}[rows]] = fill(0, rows, 0xFF)
	}
	for row := 1; row < 7; row++ { // a line
		set[uint8(0x87-row)] = fill(row, row+1, 0xFF)
	}
	set[0x94] = fill(3, 5, 0xFF)
	set[0x9C], set[0x9D] = fill(0, 8, 0xF0), fill(0, 8, 0x0F)
	set[0xA8], set[0xA6] = fill(0, 4, 0xF0), fill(0, 4, 0x0F)
	set[0xA7], set[0xA5] = fill(4, 8, 0xF0), fill(4, 8, 0x0F)
	var fall, rise [8]uint8 // the two diagonals
	for row := 0; row < 8; row++ {
		set2 := func(dst *[8]uint8, left, right uint8) { dst[row] = left | right }
		set2(&fall, 0xF0*b2u(row < 4), 0x0F*b2u(row >= 4))
		set2(&rise, 0x0F*b2u(row < 4), 0xF0*b2u(row >= 4))
	}
	set[0xA9], set[0xAA] = fall, rise
	var upLeft, lowRight, upRight, lowLeft [8]uint8
	for row := 0; row < 8; row++ {
		upLeft[row] = 0xFF << row         // the corner at the upper left
		lowRight[row] = 0xFF >> (7 - row) // the lower right
		upRight[row] = 0xFF >> row        // the upper right
		lowLeft[row] = 0xFF << (7 - row)  // the lower left
	}
	set[0xAF], set[0xB0], set[0xB1], set[0xB2] = upLeft, lowRight, upRight, lowLeft
	return set
}()

func b2u(yes bool) uint8 {
	if yes {
		return 1
	}
	return 0
}

func fill(from, to int, dots uint8) (out [8]uint8) {
	for row := from; row < to; row++ {
		out[row] = dots
	}
	return
}

// Nearest is the character whose dots are nearest a cell's pattern of
// cw x ch pixels (the top left pixel its highest bit), and how many of
// the 64 dots differ.
func Nearest(pat uint64, cw, ch int) (uint8, int) {
	var want [8]uint8
	for row := 0; row < 8; row++ {
		for col := 0; col < 8; col++ {
			pixel := row*ch/8*cw + col*cw/8
			if pat>>(cw*ch-1-pixel)&1 != 0 {
				want[row] |= 0x80 >> col
			}
		}
	}
	best, miss := uint8(Blank), 65
	for code := 0; code < 256; code++ {
		dots, ok := blocks[uint8(code)]
		if !ok {
			continue
		}
		off := 0
		for row := range dots {
			off += bits.OnesCount8(dots[row] ^ want[row])
		}
		if off < miss {
			best, miss = uint8(code), off
		}
	}
	return best, miss
}

// Look is what each class is drawn as, a table for each kind of scene.
type Look struct {
	Name  string
	Color bool
	Fill  [3][proto.NClasses]Cell
}

// flat says whether a fill is one shade all over, and if so its hue and
// whether that is the hue's bright one.
func flat(fill Cell) (hue uint8, bright, ok bool) {
	if fill.Glyph != Blank && fill.Glyph != Full {
		return 0, false, false
	}
	return fill.Hue &^ Invert, (fill.Glyph == Full) != (fill.Hue&Invert != 0), true
}

// rank is who keeps its colour where two bright fills share a cell.
var rank = [proto.NClasses]int{
	proto.CSky: 0, proto.CRough: 1, proto.CDark: 2, proto.CLeaf: 3, proto.CTrunk: 4, proto.CFairway: 5,
	proto.CWater: 6, proto.CGreen: 7, proto.CSand: 8, proto.CCup: 9,
}

// Pair is how a cell of two classes is drawn: with whose bright (the
// first's or the second's) as the character's set dots, in what hue; or
// not at all (the cell is then all one class).
func (look *Look) Pair(kind int, one, two uint8) (front int, hue uint8, ok bool) {
	hue1, lit1, flat1 := flat(look.Fill[kind][one])
	hue2, lit2, flat2 := flat(look.Fill[kind][two])
	switch {
	case !flat1 || !flat2, !lit1 && !lit2:
		return 0, 0, false
	case lit1 && lit2 && hue1 == hue2:
		return 0, 0, false
	case lit1 && !lit2:
		return 0, hue1, true
	case lit2 && !lit1:
		return 1, hue2, true
	case rank[one] > rank[two]:
		return 0, hue1, true
	}
	return 1, hue2, true
}

// PairByte is Pair as the client's tables have it (server/cmd/osigen): 0
// a cell all of one class; else 80h, 40h where the second's bright is the
// set dots, 20h where the two are one hue, and the hue.
func (look *Look) PairByte(kind int, one, two uint8) uint8 {
	front, hue, ok := look.Pair(kind, one, two)
	if !ok || one == proto.CCup || two == proto.CCup {
		return 0
	}
	out, other := 0x80|hue, two
	if front == 1 {
		out, other = out|0x40, one
	}
	if rest, _, _ := flat(look.Fill[kind][other]); rest == hue {
		out |= 0x20
	}
	return out
}

// Ranks is each class's rank.
func Ranks() (out []uint8) {
	for _, val := range rank {
		out = append(out, uint8(val))
	}
	return
}

// Glyph is one cell of a scene: all bg (pat 0), or fg where the pattern
// is set.
func (look *Look) Glyph(kind int, pat uint64, fg, bg uint8, cw, ch int) Cell {
	table := &look.Fill[kind]
	if pat == 0 {
		return table[bg]
	}
	front, hue, ok := look.Pair(kind, fg, bg)
	num := bits.OnesCount64(pat) * 2
	if !ok || fg == proto.CCup || bg == proto.CCup {
		if num > cw*ch || num == cw*ch && rank[fg] > rank[bg] {
			return table[fg]
		}
		return table[bg]
	}
	if front == 1 {
		pat ^= 1<<(cw*ch) - 1
	}
	// (three quarters of it: all of it, where the rest would be a rim of
	// the wrong hue)
	winner, other := fg, bg
	if front == 1 {
		winner, other = bg, fg
	}
	if rest, _, _ := flat(table[other]); rest != hue && bits.OnesCount64(pat)*4 >= cw*ch*3 {
		return table[winner]
	}
	code, _ := Nearest(pat, cw, ch)
	return Cell{code, hue}
}

func fills(sky, rough, fairway, green, sand, water, leaf, dark, trunk, cup Cell) [proto.NClasses]Cell {
	return [proto.NClasses]Cell{
		proto.CSky: sky, proto.CRough: rough, proto.CFairway: fairway, proto.CGreen: green, proto.CSand: sand,
		proto.CWater: water, proto.CLeaf: leaf, proto.CDark: dark, proto.CTrunk: trunk, proto.CCup: cup,
	}
}

// Screen is what the client puts in the screen's memory.
type Screen struct {
	Shape *Shape
	Color bool
	Want  []Cell
}

// NewScreen is a blank one.
func NewScreen(shape *Shape, color bool) *Screen {
	scr := &Screen{Shape: shape, Color: color, Want: make([]Cell, shape.Cols*shape.Rows)}
	for idx := range scr.Want {
		scr.Want[idx] = Cell{Blank, Plain}
	}
	return scr
}

// Text writes letters from a row and column on, cut at the screen's edge.
func (scr *Screen) Text(row, col int, text string, hue uint8) {
	for idx := 0; idx < len(text) && col+idx < scr.Shape.Cols; idx++ {
		scr.Want[row*scr.Shape.Cols+col+idx] = Cell{text[idx], hue}
	}
}
