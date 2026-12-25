// Package o2 is the Magnavox Odyssey 2's screen (the Philips Videopac's) as
// FujiNet Golf's client makes it (src/o2). The console's video chip, the
// Intel 8244, has no bitmap and no characters of the program's own. What it
// has, and what the picture is made of:
//
//   - a background colour, one of eight dim ones, and a grid in one colour of
//     sixteen; both can change on any line;
//   - the grid, ten columns by eight rows: filled, a cell is 16 pixels by 24
//     lines. It can be loaded again on the way down the screen, but not while
//     it shows: a load leaves four lines with no grid in them;
//   - twelve characters and four rows of four (quads) out of a font in ROM,
//     each eight pixels wide in one of eight bright colours, anywhere on the
//     screen; two may not overlap;
//   - four sprites of 8 by 8 (the client's own shapes): what moves.
//
// The server fits a hole to this (internal/project/fitvdc.go) and sends the
// client the registers themselves.
package o2

import "fujigolf/internal/proto"

// The picture: the grid's first six rows, 160 pixels by 144 lines, a pixel
// 1.7 lines wide.
const (
	PicW  = 160
	PicH  = 144
	Par   = 109
	Cols  = 10 // the grid's columns
	ColW  = 16
	GridH = 24 // lines a row of the grid

	PicLine = 24 // the screen's line of the picture's row 0
	PicX    = 8  // the X register of an object at the picture's column 0
	Lines   = 243
)

// What a picture may hold, and how near two changes on the way down may be.
const (
	MaxSingles = 7  // characters in a view: the gauge has the other five
	MapSingles = 12 // ...on the map, which has no gauge
	MaxQuads   = 4
	MaxBands   = 10 // changes, the first (row 0) among them
	MaxLoads   = 4  // loads of the grid, the first among them

	Seam     = 4 // lines a load shows no grid in
	AfterInk = 4 // lines from a change of colours to the next change
	AfterGrd = 8 // ...from a load
)

// Palette indices: MAME's and the 8244's order. The background and a dim
// grid are 0-7; a bright grid, the characters and the sprites 8-15.
const (
	Black = iota
	DimRed
	DimGreen
	Khaki
	DimBlue
	DimViolet
	DimCyan
	Silver
	Grey
	Red
	Green
	Tan
	Blue
	Violet
	Cyan
	White
)

// Palette is the colours as MAME has them, calibrated to a real Videopac.
var Palette = [16]uint32{
	0x000000, 0x790000, 0x006D07, 0x77670B, 0x1A37BE, 0x94309F, 0x2AAABE, 0xCECECE,
	0x676767, 0xC75151, 0x56C469, 0xC6B86A, 0x5C80F6, 0xDC84E8, 0x77E6EB, 0xFFFFFF,
}

// ColorReg is the colour register ($A3) for a background (0-7) and a grid
// (0-15): the register has the three guns the other way round.
func ColorReg(back, grid uint8) uint8 {
	flip := func(ink uint8) uint8 { return ink&1<<2 | ink&2 | ink>>2&1 }
	return flip(back)<<3 | flip(grid) | grid>>3<<6
}

// ColorInks is ColorReg's inverse.
func ColorInks(reg uint8) (back, grid uint8) {
	flip := func(guns uint8) uint8 { return guns&1<<2 | guns&2 | guns>>2&1 }
	return flip(reg >> 3 & 7), flip(reg&7) | reg>>6&1<<3
}

// Band is a change on the way down the picture: from row Row the colours
// are Back and Grid, and with Load the grid's ten columns are loaded (a bit
// for each of the grid's own rows, the top one's lowest). A load that is not
// at row 0 leaves Seam rows with no grid.
type Band struct {
	Row        int
	Back, Grid uint8
	Load       bool
	Cols       [Cols]uint8
}

// Char is one character: its place in the picture, its glyph from row From
// of it down (the ROM's rows are two lines each), its colour (8-15).
type Char struct {
	X, Y  int
	Glyph uint8
	From  uint8
	Ink   uint8
}

// Lines is how many lines a character shows.
func (ch Char) Lines() int { return 2 * (7 - int(ch.From)) }

// Regs is the character's four registers: Y, X, the pointer into the font
// and the control byte. The chip adds half of Y to the pointer.
func (ch Char) Regs() [4]uint8 {
	line := ch.Y + PicLine
	point := int(ch.Glyph)*8 + int(ch.From) - line/2
	return [4]uint8{uint8(line), uint8(ch.X + PicX), uint8(point), uint8(point>>8&1) | ch.Ink&7<<1}
}

// CharOf is Regs' inverse.
func CharOf(regs [4]uint8) Char {
	point := (int(regs[2]) | int(regs[3]&1)<<8) + int(regs[0])/2
	return Char{X: int(regs[1]) - PicX, Y: int(regs[0]) - PicLine,
		Glyph: uint8(point >> 3 & 63), From: uint8(point & 7), Ink: 8 | regs[3]>>1&7}
}

// Quad is four characters on one line, 16 pixels apart; one that shows
// nothing is the font's blank.
type Quad struct {
	X, Y int
	At   [4]Char // (each with its own X, and the quad's Y)
}

// Regs is the quad's ten registers: Y, X, then each character's pointer and
// control byte.
func (qd Quad) Regs() (out [10]uint8) {
	out[0], out[1] = uint8(qd.Y+PicLine), uint8(qd.X+PicX)
	for num, ch := range qd.At {
		regs := ch.Regs()
		out[2+2*num], out[3+2*num] = regs[2], regs[3]
	}
	return out
}

// QuadOf is Regs' inverse.
func QuadOf(regs [10]uint8) Quad {
	qd := Quad{X: int(regs[1]) - PicX, Y: int(regs[0]) - PicLine}
	for num := range qd.At {
		qd.At[num] = CharOf([4]uint8{regs[0], uint8(qd.X + 16*num + PicX), regs[2+2*num], regs[3+2*num]})
	}
	return qd
}

// Picture is a hole as the chip shows it.
type Picture struct {
	Bands   []Band
	Singles []Char
	Quads   []Quad
}

// Ground is the picture's background and grid, a palette index a pixel.
func (pic *Picture) Ground() []uint8 {
	out := make([]uint8, PicW*PicH)
	var now Band
	var cols [Cols]uint8
	at, seam := 0, 0
	for row := 0; row < PicH; row++ {
		if at < len(pic.Bands) && pic.Bands[at].Row == row {
			now = pic.Bands[at]
			if now.Load {
				cols = now.Cols
				if row > 0 {
					seam = row + Seam
				}
			}
			at++
		}
		for col := 0; col < PicW; col++ {
			ink := now.Back
			if row >= seam && cols[col/ColW]>>(row/GridH)&1 != 0 {
				ink = now.Grid
			}
			out[row*PicW+col] = ink
		}
	}
	return out
}

// Pixels is the picture, a palette index a pixel.
func (pic *Picture) Pixels() []uint8 {
	out := pic.Ground()
	for _, qd := range pic.Quads {
		for _, ch := range qd.At {
			ch.Draw(out)
		}
	}
	for _, ch := range pic.Singles {
		ch.Draw(out)
	}
	return out
}

// Draw puts the character on a picture.
func (ch Char) Draw(pix []uint8) {
	bits := Glyph(ch.Glyph)
	for line := 0; line < ch.Lines(); line++ {
		row := ch.Y + line
		if row < 0 || row >= PicH {
			continue
		}
		for col := 0; col < 8; col++ {
			if x := ch.X + col; bits[int(ch.From)+line/2]>>(7-col)&1 != 0 && x >= 0 && x < PicW {
				pix[row*PicW+x] = ch.Ink
			}
		}
	}
}

// Look is what the classes are drawn as: the colour each ought to have, for
// each kind of scene.
type Look struct {
	Name string
	Want [3][proto.NClasses]uint8
}

func wants(sky, rough, fairway, green, sand, water, leaf, dark, trunk, cup uint8) [proto.NClasses]uint8 {
	return [proto.NClasses]uint8{
		proto.CSky: sky, proto.CRough: rough, proto.CFairway: fairway, proto.CGreen: green, proto.CSand: sand,
		proto.CWater: water, proto.CLeaf: leaf, proto.CDark: dark, proto.CTrunk: trunk, proto.CCup: cup,
	}
}

// Client is the look the client has.
var Client = &Looks[0]

// Looks are the ones that were compared; the client's is the first.
var Looks = []Look{
	{Name: "white", Want: [3][proto.NClasses]uint8{ // the green white, the sand tan, trees bright
		wants(DimCyan, DimGreen, Green, White, Tan, DimBlue, Green, Green, Khaki, Black),
		wants(DimCyan, DimGreen, DimGreen, Green, Tan, DimBlue, DimGreen, DimGreen, Khaki, Green),
		wants(DimCyan, DimGreen, Green, White, Tan, Blue, Grey, Grey, Grey, White),
	}},
	{Name: "dusk", Want: [3][proto.NClasses]uint8{ // ...trees dim
		wants(DimCyan, DimGreen, Green, White, Tan, DimBlue, DimGreen, DimGreen, Khaki, Black),
		wants(DimCyan, DimGreen, DimGreen, Green, Tan, DimBlue, DimGreen, DimGreen, Khaki, Green),
		wants(DimCyan, DimGreen, Green, White, Tan, Blue, Grey, Grey, Grey, White),
	}},
	{Name: "tan", Want: [3][proto.NClasses]uint8{ // the mock-up's: the green tan, the sand white, trees dim
		wants(DimCyan, DimGreen, Green, Tan, White, DimBlue, DimGreen, DimGreen, Khaki, Black),
		wants(DimCyan, DimGreen, DimGreen, Tan, White, DimBlue, DimGreen, DimGreen, Khaki, Tan),
		wants(DimCyan, DimGreen, Green, Tan, White, Blue, Grey, Grey, Grey, Tan),
	}},
	{Name: "mint", Want: [3][proto.NClasses]uint8{ // the green the light cyan, the sand tan
		wants(DimCyan, DimGreen, Green, Cyan, Tan, DimBlue, DimGreen, DimGreen, Khaki, Black),
		wants(DimCyan, DimGreen, DimGreen, Green, Tan, DimBlue, DimGreen, DimGreen, Khaki, Green),
		wants(DimCyan, DimGreen, Green, Cyan, Tan, Blue, Grey, Grey, Grey, Cyan),
	}},
}

// LookNamed finds a look (nil: none).
func LookNamed(name string) *Look {
	for num := range Looks {
		if Looks[num].Name == name {
			return &Looks[num]
		}
	}
	return nil
}
