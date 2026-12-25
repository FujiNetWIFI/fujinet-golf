// Package studio2 is the RCA Studio II client's screen as the server's
// tools draw it: the patterns of the classes, the golfer, the gauge, the
// words. src/studio2 is held to it.
package studio2

import (
	"image"
	"image/color"

	"fujigolf/internal/proto"
)

// The screen: the FujiNet cartridge's 64 by 128 raster, whose last eight
// lines are the cartridge's own. The picture is the first 96; four rows of
// the cartridge's small letters are under it.
const (
	PicW  = 64
	PicH  = 96
	Lines = 120
	Par   = 210 // a dot is 210/64 lines wide (100 by 246 dots on a 4:3 tube)
)

// Pattern is a class's four rows, bit 3 the left dot; a dot is lit where
// its bit (by the picture's column and row) is set.
type Pattern [4]uint8

// Patterns by class. The sky is lit and the trees are dark; the more a
// ground is mown the lighter it is.
var Patterns = [proto.NClasses]Pattern{
	proto.CSky:     {15, 15, 15, 15},
	proto.CRough:   {0x8, 0x0, 0x2, 0x0},
	proto.CFairway: {0xA, 0x5, 0xA, 0x5},
	proto.CGreen:   {15, 15, 15, 15},
	proto.CSand:    {0x7, 0xF, 0xD, 0xF},
	proto.CWater:   {15, 15, 0, 0},
	proto.CLeaf:    {0, 0, 0, 0},
	proto.CDark:    {0, 0, 0, 0},
	proto.CTrunk:   {0, 0, 0, 0},
	proto.CCup:     {0, 0, 0, 0},
}

// Screen is the raster, true where a dot is lit.
type Screen [Lines][PicW]bool

// Plot sets a dot; one off the raster is nowhere.
func (scr *Screen) Plot(col, line int, lit bool) {
	if col >= 0 && col < PicW && line >= 0 && line < Lines {
		scr[line][col] = lit
	}
}

// Picture draws a scene's classes.
func (scr *Screen) Picture(pix []uint8) {
	for row := 0; row < PicH; row++ {
		for col := 0; col < PicW; col++ {
			scr[row][col] = Patterns[pix[row*PicW+col]][row&3]>>(3-col&3)&1 != 0
		}
	}
}

// Stamp draws a shape in the picture: its '#' dark, its 'o' lit, the rest
// what was there. The cartridge does it with a sprite and its mask.
func (scr *Screen) Stamp(left, top int, shape []string) {
	for row, bits := range shape {
		for col, bit := range bits {
			if top+row < PicH && (bit == '#' || bit == 'o') {
				scr.Plot(left+col, top+row, bit == 'o')
			}
		}
	}
}

// Image is the screen at wide by tall pixels a dot.
func (scr *Screen) Image(wide, tall, lines int) *image.RGBA {
	img := image.NewRGBA(image.Rect(0, 0, PicW*wide, lines*tall))
	for posY := 0; posY < lines*tall; posY++ {
		for posX := 0; posX < PicW*wide; posX++ {
			ink := color.RGBA{A: 255}
			if scr[posY/tall][posX/wide] {
				ink = color.RGBA{R: 255, G: 255, B: 255, A: 255}
			}
			img.SetRGBA(posX, posY, ink)
		}
	}
	return img
}

// Bits is the first `lines` lines as the raster holds them: eight bytes a
// line, the high bit the left dot.
func (scr *Screen) Bits(lines int) []byte {
	out := make([]byte, lines*PicW/8)
	for line := 0; line < lines; line++ {
		for col, lit := range scr[line] {
			if lit {
				out[line*PicW/8+col/8] |= 0x80 >> (col & 7)
			}
		}
	}
	return out
}
