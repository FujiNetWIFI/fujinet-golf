// Package pmd85 is the Tesla PMD 85 client's screen, kept where the server's
// tools can use it: each class's hue and dots in each of the machine's
// colour modes, the video bytes a scene becomes, what stands and moves on
// it, the swing gauge, the golfer and the words. refview's pictures are
// drawn with it, and the client's tables are to be written from it, so that
// the reference and the machine's memory are the same bytes.
//
// The screen is 288 dots by 256 lines. A video byte is six dots, the lowest
// bit leftmost, and in its top two bits an attribute: on a monitor of one
// colour full or half bright, on RGBM one of four colours. A ColorACE makes
// one of seven colours of the attributes of two lines together, an even one
// and the odd one under it. A dot that is not lit is black whatever the
// attribute. So a cell is a byte by two lines, and it has one hue and black:
// every class is a hue and a pattern of dots, and where two hues meet in a
// cell one of them gives way (Key).
package pmd85

import (
	"image/color"

	"fujigolf/internal/proto"
)

// The screen, and the picture's place on it.
const (
	Wide  = 288
	High  = 256
	Cols  = Wide / CellW
	CellW = 6
	CellH = 2
	PicW  = Wide
	PicH  = 192
	PicY  = 24 // its first line: even, or a ColorACE's pairs would not be its cells
	PicR  = PicH / CellH
	Par   = 76   // a dot is 1.19 lines wide
	Scene = 3072 // the most a scene's bytes may be (the built-in courses' largest is 2.2K)
)

// Dots is a byte's six dots, Attr its attribute.
const (
	Dots = 0x3F
	Attr = 0xC0
)

// A Hue is the attributes of a cell's two lines.
type Hue [CellH]byte

// The attributes: what RGBM shows of each. ColorACE shows two lines alike
// the same way, and Green with another as a colour of its own.
const (
	attrGreen   = 0x00 // (one colour: full bright)
	attrRed     = 0x40 // (half bright)
	attrBlue    = 0x80 // (blinks on a monitor of one colour: never used there)
	attrMagenta = 0xC0
)

var (
	Green   = Hue{attrGreen, attrGreen}
	Red     = Hue{attrRed, attrRed}
	Blue    = Hue{attrBlue, attrBlue}
	Magenta = Hue{attrMagenta, attrMagenta}
	Yellow  = Hue{attrGreen, attrRed}
	Cyan    = Hue{attrGreen, attrBlue}
	White   = Hue{attrGreen, attrMagenta}
	Full    = Green // one colour's two
	Half    = Red
)

// A Fill is how a class is drawn: its hue, and its dots on the picture's
// lines 0 to 3 and round again, the lowest bit leftmost. A class with no
// dots is black in any hue.
type Fill struct {
	Hue  Hue
	Dots [4]byte
}

func (fill Fill) black() bool { return fill.Dots == [4]byte{} }

func dots(hue Hue, rows ...string) Fill {
	fill := Fill{Hue: hue}
	for line := range fill.Dots {
		fill.Dots[line] = rowBits(rows[line%len(rows)])
	}
	return fill
}

func rowBits(row string) (out byte) {
	for col, mark := range row {
		if mark == '#' {
			out |= 1 << col
		}
	}
	return
}

// A Mode is a way to look at the screen, and the fills for it.
type Mode struct {
	Name   string
	Signal Signal
	Fills  [proto.NClasses]Fill
	Flag   Hue
	Seats  [4]Hue // the seats' names
	Zones  [3]Hue // the gauge: over 100%, up to it, under the line
	Words  [4]Hue // the row over the picture, the three under it
}

// Signal is the kind of monitor.
type Signal int

const (
	OneColour Signal = iota
	RGBM
	ColorACE
)

const (
	solid = "######"
	none  = "......"
)

var black = dots(Green, none)

// Modes are the client's three, in the order it has them in.
// The grass and the leaves are the Apple II's for one colour (apple2.HGRMono)
// as near as a byte of six dots lets them be, its rows being of four: dots
// evenly apart, one in four lit for the leaves, two for the rough, three for
// the fairway.
var Modes = []*Mode{
	{Name: "mono", Signal: OneColour, Fills: [proto.NClasses]Fill{
		proto.CSky:     dots(Half, solid),
		proto.CRough:   dots(Half, "#.#.#.", ".#.#.#"),
		proto.CFairway: dots(Full, ".#.#.#", solid, "#.#.#.", solid),
		proto.CGreen:   dots(Full, solid, "##.###", solid, "#####."),
		proto.CSand:    dots(Full, solid),
		proto.CWater:   dots(Half, solid, none),
		proto.CLeaf:    dots(Half, "#.#.#.", none, ".#.#.#", none),
		proto.CDark:    black, proto.CTrunk: black, proto.CCup: black,
	}, Flag: Full, Seats: [4]Hue{Full, Half, Full, Half},
		Zones: [3]Hue{Half, Full, Half}, Words: [4]Hue{Full, Full, Half, Half}},
	{Name: "rgbm", Signal: RGBM, Fills: [proto.NClasses]Fill{
		proto.CSky:     dots(Blue, solid),
		proto.CRough:   dots(Green, "#.#.#.", ".#.#.#"),
		proto.CFairway: dots(Green, ".#.#.#", solid, "#.#.#.", solid),
		proto.CGreen:   dots(Green, solid, "##.###", solid, "#####."),
		proto.CSand:    dots(Magenta, solid),
		proto.CWater:   dots(Blue, solid, none),
		proto.CLeaf:    dots(Green, "#.#.#.", none, ".#.#.#", none),
		proto.CDark:    black, proto.CTrunk: black, proto.CCup: black,
	}, Flag: Red, Seats: [4]Hue{Red, Blue, Green, Magenta},
		Zones: [3]Hue{Red, Green, Blue}, Words: [4]Hue{Green, Green, Magenta, Green}},
	{Name: "ace", Signal: ColorACE, Fills: [proto.NClasses]Fill{
		proto.CSky:     dots(Cyan, solid),
		proto.CRough:   dots(Green, "#.#.#.", ".#.#.#"),
		proto.CFairway: dots(Green, solid),
		proto.CGreen:   dots(Yellow, solid),
		proto.CSand:    dots(White, solid, "##.###", solid, "#####."),
		proto.CWater:   dots(Blue, solid),
		proto.CLeaf:    dots(Green, "#.#.#.", none, ".#.#.#", none),
		proto.CDark:    black, proto.CTrunk: black, proto.CCup: black,
	}, Flag: Red, Seats: [4]Hue{Red, Blue, White, Magenta},
		Zones: [3]Hue{Red, Green, Blue}, Words: [4]Hue{White, Yellow, Cyan, Green}},
}

// Screen is the video memory that shows: 48 bytes a line.
type Screen struct {
	Mode *Mode
	Byte [High][Cols]byte
}

// NewScreen is a black screen.
func NewScreen(mode *Mode) *Screen { return &Screen{Mode: mode} }

// Picture puts a decoded scene's classes on the screen. Each run of a class
// on a cell's two lines bids for the cell's hue (Key); every class keeps its
// own dots, in whichever hue.
func (scr *Screen) Picture(pix []uint8) {
	// a run of over 271 dots comes as two (docs/PROTOCOL.md), which bid apart
	split := make([]bool, len(pix)+1)
	for at, from := 1, 0; at < len(pix); at++ {
		if at%PicW == 0 || pix[at] != pix[from] {
			from = at
		} else if at-from == 271 {
			split[at], from = true, at
		}
	}
	for top := 0; top < PicH; top += CellH {
		for col := 0; col < Cols; col++ {
			var out [CellH]byte
			key := byte(0xFF)
			for line := range out {
				cell := pix[(top+line)*PicW+col*CellW:][:CellW]
				for dot, from := 0, 0; dot < CellW; dot++ {
					class := cell[dot]
					out[line] |= scr.Mode.Fills[class].Dots[(top+line)&3] & (1 << dot)
					if dot+1 == CellW || cell[dot+1] != class || split[(top+line)*PicW+col*CellW+dot+1] {
						key = min(key, scr.Mode.Key(class, dot+1-from))
						from = dot + 1
					}
				}
			}
			scr.Byte[PicY+top][col] = key<<4&Attr | out[0]
			scr.Byte[PicY+top+1][col] = key<<6 | out[1]
		}
	}
}

// palette is the FujiNet Go desktop's (GPMD85's): a cell's colour by its
// attributes, or'ed, and 4 when they have no bit in common.
var palette = [8]color.RGBA{
	{0, 0, 0, 255}, {255, 80, 80, 255}, {80, 80, 255, 255}, {255, 80, 255, 255},
	{80, 255, 80, 255}, {255, 255, 80, 255}, {80, 255, 255, 255}, {255, 255, 255, 255},
}

// At is the colour of a dot.
func (scr *Screen) At(col, line int) color.RGBA {
	here := scr.Byte[line][col/CellW]
	if here>>(col%CellW)&1 == 0 {
		return palette[0]
	}
	attr := here >> 6
	switch scr.Mode.Signal {
	case ColorACE:
		other := scr.Byte[line^1][col/CellW] >> 6
		idx := attr | other
		if attr&other == 0 {
			idx |= 4
		}
		return palette[idx]
	case RGBM:
		if attr == 0 {
			return palette[4]
		}
		return palette[attr]
	}
	if attr&1 != 0 {
		return color.RGBA{191, 191, 191, 255}
	}
	return palette[7]
}
