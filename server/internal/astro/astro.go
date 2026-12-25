// Package astro is the Bally Astrocade client's screen, kept where the
// server's tools can use it: the machine's 256 colours, each class's ramp
// of them, where the client draws what moves, the letters, the gauge, and
// a painter of the whole screen as the tube shows it, band by band. The
// client's tables are written from these (cmd/astrogen), so refview's
// pictures and the machine's memory are the same bytes.
//
// The display is 160 pixels by 102 lines of two bits a pixel in the
// machine's only RAM, 4K: a line is 40 bytes and what is not shown is the
// client's variables. A pixel's two bits pick one of four colour registers:
// the left four where it is left of the colour boundary, the right four
// elsewhere. The boundary is on a byte (four pixels), and it and the eight
// registers may be written as the display goes by: that is the split
// family's bands (project/fitsplit.go).
package astro

import (
	"fujigolf/internal/ibmpc"
	"fujigolf/internal/intv"
	"fujigolf/internal/proto"
)

// The screen: a row of words, the picture, a row of words. A row of words
// is five lines of letters, and there are two blank lines between it and
// the picture: all eight registers are changed while those go by, which
// takes a scanline and a half, and four scanlines give that a scanline to
// be early or late in.
const (
	PicW      = 160
	PicH      = 56
	LineBytes = 40
	Cols      = 40 // letters a row
	HeadLine  = 0  // the header's first line
	Blank     = 2  // the blank lines between words and picture
	PicLine   = HeadLine + 5 + Blank
	UnderLine = PicLine + PicH    // the blank lines under the picture
	WordsLine = UnderLine + Blank // the words' first line
	Lines     = WordsLine + 5
	Scan      = 2 // scanlines a line
)

// Colours of what the client draws itself.
const (
	Black = 0x00
	White = 0x07
	Grey  = 0x04
)

// Steps is how many steps a ramp has, far to near: VGA's (ibmpc.RampTop+1),
// which the Astrocade's picture is shaded after.
const Steps = ibmpc.RampTop + 1

// how a class is shaded down the picture
const (
	shadeFlat   = iota // one colour
	shadeSky           // from the top of the picture to the horizon
	shadeGround        // from the horizon to the bottom row
	shadeTree          // down the whole picture: it stands up
)

var shadeKind = [proto.NClasses]uint8{
	proto.CSky: shadeSky, proto.CRough: shadeGround, proto.CFairway: shadeGround, proto.CGreen: shadeGround,
	proto.CSand: shadeGround, proto.CWater: shadeGround, proto.CLeaf: shadeTree, proto.CDark: shadeTree,
	proto.CTrunk: shadeTree, proto.CCup: shadeFlat,
}

// Step is how far down its ramp a class is on a row of a scene of a kind
// (proto.Sk*) whose horizon is that row (-1: above the picture): 0 far (the
// sky's: the top) to Steps-1 near (the sky's: the horizon). The map is
// flat, one step of each ramp.
func Step(class uint8, row, horizon, kind, height int) int {
	shade := shadeKind[class]
	if shade == shadeFlat {
		return 0
	}
	if kind == proto.SkMap {
		if shade == shadeSky {
			return Steps - 1
		}
		return ibmpc.MapStep
	}
	part := func(num, den int) int {
		if den <= 0 {
			return 0
		}
		return max(0, min(Steps-1, (2*num*(Steps-1)+den)/(2*den)))
	}
	top := max(horizon, 0)
	switch shade {
	case shadeSky:
		if row >= top || top < 2 {
			return Steps - 1
		}
		return part(row, top-1)
	case shadeGround:
		return part(row-top, height-1-top)
	}
	return part(row, height-1)
}

// Target is the colour VGA shows for a class at a step of its ramp, eight
// bits a gun: what the Astrocade's is chosen to look like.
func Target(class uint8, step int) uint32 {
	far, near := ibmpc.VGAEnds(class)
	var out uint32
	for shift := 16; shift >= 0; shift -= 8 {
		one, two := int(far>>uint(shift))&255, int(near>>uint(shift))&255
		out |= uint32((one*(Steps-1-step)+two*step+(Steps-1)/2)/(Steps-1)) << uint(shift)
	}
	return out
}

// Look is the client's colours: each class's at each step of its ramp, and
// those of what it draws itself.
type Look struct {
	Name  string
	Ramp  [proto.NClasses][Steps]uint8
	Flag  uint8
	Seat  [proto.Seats]uint8
	Zone  [3]uint8 // the gauge's: over 100%, the swing, under the line
	level [proto.NClasses][Steps]uint8
	shade [proto.NClasses][]uint8
}

// index numbers each class's colours in the order its ramp meets them: a
// band says which by that number (the shade of an ink).
func (lk *Look) index() {
	for class := range lk.Ramp {
		lk.shade[class] = lk.shade[class][:0]
		for step, colour := range lk.Ramp[class] {
			at := -1
			for num, have := range lk.shade[class] {
				if have == colour {
					at = num
				}
			}
			if at < 0 {
				at = len(lk.shade[class])
				lk.shade[class] = append(lk.shade[class], colour)
			}
			lk.level[class][step] = uint8(at)
		}
	}
}

// Shades is a class's colours, by shade.
func (lk *Look) Shades(class uint8) []uint8 { return lk.shade[class] }

// Level is the shade of an ink on a row of a scene (project.SplitShape's):
// a class's step down its ramp, as the number of the colour it has there.
func (lk *Look) Level(ink uint8, row, horizon, kind, height int) uint8 {
	if ink >= proto.NClasses {
		return 0
	}
	return lk.level[ink][Step(ink, row, horizon, kind, height)]
}

// Colour is the colour byte of an ink as a band holds it (its shade in the
// high four bits), when it is seat's shot.
func (lk *Look) Colour(ink uint8, seat int) uint8 {
	kind, shade := ink&proto.InkMask, int(ink>>4)
	switch {
	case kind < proto.NClasses:
		return lk.shade[kind][min(shade, len(lk.shade[kind])-1)]
	case kind == proto.InkWhite:
		return White
	case kind == proto.InkFlag:
		return lk.Flag
	case kind == proto.InkGolfer:
		return lk.Seat[seat&(proto.Seats-1)]
	}
	return Black
}

// The golfer is the Intellivision's: sixteen pixels square (the pixels are
// the same shape), left of the ball with his feet on its row.
const (
	GolferW     = 16
	GolferH     = intv.GolferRows
	GolferPoses = intv.GolferPoses
)

// GolferBox is where the golfer is drawn for a ball at rest on (ballX,
// ballY).
func GolferBox(ballX, ballY int) (left, top, wide, tall int) {
	return max(ballX-GolferW, 0), max(ballY-intv.GolferFeet, 0), GolferW, GolferH
}

// AimBox is the box of the aim mark at pixel markX on a row: three pixels
// wide, two rows, its point on the row.
func AimBox(markX, row int) (left, top, wide, tall int) { return markX - 1, row - 1, 3, 2 }

// FlagShape is the flag of a pin `tall` rows high: its rows and its width.
func FlagShape(tall int) (rows, wide int) {
	rows, wide = min(max(tall/3, 2), 5), 4
	if tall > 12 {
		wide = 6
	}
	return rows, wide
}
