// Package apple2gs is the Apple IIgs client's picture (src/apple2gs), kept
// where the server's tools can use it: the palettes, which of them each
// scanline shows, the pixel values a decoded scene becomes, and what moves
// over it. The client's tables are written from these, so refview's
// pictures and the machine's screen memory are the same bytes.
//
// The screen is Super Hi-Res, 320 by 200: a pixel is one of sixteen
// colours, and each scanline takes its sixteen from one of sixteen
// palettes (its scan-line control byte), of four bits a gun. The hole is
// the top 168 lines and has palettes 0-14, made for each scene from its
// horizon; four rows of words are under it, in palette 15.
//
// Of a palette's sixteen, seven are the same in every one: what moves is
// drawn in them (and the grain of the sand and the water). The rest are
// the picture's, a step nearer in each palette: over the horizon seven
// blues, under it the ground's classes; and the trees, which stand across
// both, in all of them. Lines go back and forth between two palettes on
// the way from one to the next, so the steps do not show.
package apple2gs

import (
	"image"
	"image/color"

	"fujigolf/internal/ibmpc"
	"fujigolf/internal/proto"
)

const (
	Wide     = 320 // the screen and the picture, across
	PicH     = 168 // the picture's rows, from the screen's top
	High     = 200
	Cols     = 40
	WordRow  = PicH / 8 // the first row of words
	WordRows = 4
	Palettes = 16
	WordPal  = 15 // the words' palette
	PicPals  = 15 // the picture's: 0-14
	SkyPals  = 3  // ...of them the sky's, when there is a sky
)

// The slots of the picture's palettes.
const (
	Black    = 0
	Rough    = 1 // 1-7 are the ground's under the horizon, the sky's over it
	RoughG   = 2 // (G: its grain)
	Fairway  = 3
	FairwayG = 4
	Green    = 5
	Sand     = 6
	Water    = 7
	Leaf     = 8
	Dark     = 9
	Brown    = 10 // from here on the same in every palette
	Blue     = 11
	Skin     = 12
	Red      = 13
	Lime     = 14
	White    = 15

	SkySlot  = 1 // the first of the sky's
	SkySlots = 7
)

// SkyShades is the sky's steps: each of its palettes begins with the last
// step of the one before.
const SkyShades = SkyPals*(SkySlots-1) + 1

// RGB4 is a colour as a palette holds it: $0RGB.
type RGB4 uint16

func to4(rgb uint32) RGB4 {
	gun := func(shift uint) RGB4 { return RGB4((rgb>>shift&255)*15+127) / 255 }
	return gun(16)<<8 | gun(8)<<4 | gun(0)
}

// RGBA is the colour on a screen.
func (c RGB4) RGBA() color.RGBA {
	return color.RGBA{uint8(c>>8&15) * 17, uint8(c>>4&15) * 17, uint8(c&15) * 17, 255}
}

// Fixed is the colours every one of the picture's palettes has.
var Fixed = map[int]RGB4{Black: 0x000, Brown: 0x742, Blue: 0x47D, Skin: 0xDA7, Red: 0xE32, Lime: 0x8D5, White: 0xFFF}

// Palette is one of the sixteen.
type Palette [16]RGB4

// Shade is one scene's palettes and which each of its lines shows.
type Shade struct {
	Pal  [PicPals]Palette
	Line [PicH]uint8
	Sky  [PicH][2]uint8 // the sky's slot on a line, at even and at odd x
}

// Unit is the end of a ramp: how near a colour is, in 256ths.
const Unit = 256

func mix(far, near uint32, part int) RGB4 {
	part = min(max(part, 0), Unit)
	var out uint32
	for shift := uint(0); shift <= 16; shift += 8 {
		out |= uint32((int(far>>shift&255)*(Unit-part)+int(near>>shift&255)*part+Unit/2)/Unit) << shift
	}
	return to4(out)
}

const (
	grainStep = 40  // how much nearer (so darker) a grain is than its class
	mapPart   = 176 // how near all of the map is
)

// ramp is class's colour that near; past the near end it darkens.
func ramp(class uint8, part int) RGB4 {
	far, near := ibmpc.VGAEnds(class)
	if part > Unit {
		over := part - Unit
		return mix(near, 0, over/2)
	}
	return mix(far, near, part)
}

func fixed() (pal Palette) {
	for slot, val := range Fixed {
		pal[slot] = val
	}
	return pal
}

func trees(pal *Palette, part int) {
	pal[Leaf] = ramp(proto.CLeaf, part)
	pal[Dark] = ramp(proto.CDark, part)
}

func ground(pal *Palette, part int) {
	pal[Rough], pal[RoughG] = ramp(proto.CRough, part), ramp(proto.CRough, part+grainStep)
	pal[Fairway], pal[FairwayG] = ramp(proto.CFairway, part), ramp(proto.CFairway, part+grainStep)
	pal[Green] = ramp(proto.CGreen, part)
	pal[Sand] = ramp(proto.CSand, part)
	pal[Water] = ramp(proto.CWater, part)
}

// which of four lines take the next palette, by the quarter of the way
var order = [4]int{0, 2, 1, 3}

// ...and of the sky's four pixels [x&1][y&1] the next step
var skyOrder = [2][2]int{{0, 2}, {3, 1}}

// NewShade makes a scene's: its horizon's row (-1: above the picture) and
// its kind (proto.Sk*).
func NewShade(horizon, kind int) *Shade {
	out := &Shade{}
	for idx := range out.Pal {
		out.Pal[idx] = fixed()
	}
	if kind == proto.SkMap { // flat: one palette
		for idx := range out.Pal {
			trees(&out.Pal[idx], mapPart)
			ground(&out.Pal[idx], mapPart)
		}
		return out
	}
	sky := SkyPals
	if horizon < 1 {
		horizon, sky = 0, 0
	}
	horizon = min(horizon, PicH-2)
	for idx := 0; idx < sky; idx++ {
		for slot := 0; slot < SkySlots; slot++ {
			step := idx*(SkySlots-1) + slot
			out.Pal[idx][SkySlot+slot] = ramp(proto.CSky, step*Unit/(SkyShades-1))
		}
		trees(&out.Pal[idx], (2*idx+1)*horizon*Unit/(2*sky*(PicH-1)))
	}
	for row := 0; row < horizon; row++ {
		level := row * (4*(SkyShades-1) - 1) / max(1, horizon-1)
		step, part := level>>2, level&3
		pal := min(step/(SkySlots-1), sky-1)
		out.Line[row] = uint8(pal)
		for odd := range out.Sky[row] {
			slot := step - pal*(SkySlots-1)
			if part > skyOrder[odd][row&1] {
				slot++
			}
			out.Sky[row][odd] = uint8(SkySlot + slot)
		}
	}
	steps, rows := PicPals-sky-1, PicH-1-horizon
	for idx := 0; idx <= steps; idx++ {
		ground(&out.Pal[sky+idx], idx*Unit/steps)
		trees(&out.Pal[sky+idx], (horizon+idx*rows/steps)*Unit/(PicH-1))
	}
	for row := horizon; row < PicH; row++ {
		level := (row - horizon) * 4 * steps / rows
		pal := level >> 2
		if level&3 > order[row&3] {
			pal++
		}
		out.Line[row] = uint8(sky + pal)
	}
	return out
}

// Fill is a class's slot, its grain's, and which grain it has: 0 none, 1
// thin (a pixel in five), 2 thick (one in two). The sky's slot is its
// line's (Shade.Sky).
type Fill struct{ Slot, Grain, Kind uint8 }

// Fills is each class's.
var Fills = [proto.NClasses]Fill{
	proto.CRough: {Rough, RoughG, 2}, proto.CFairway: {Fairway, FairwayG, 1}, proto.CGreen: {Green, Lime, 1},
	proto.CSand: {Sand, Skin, 1}, proto.CWater: {Water, Blue, 1}, proto.CLeaf: {Leaf, Dark, 1},
	proto.CDark: {Dark, Dark, 0}, proto.CTrunk: {Brown, Brown, 0}, proto.CCup: {Black, Black, 0},
}

// Value is class's pixel at col, row.
func (sh *Shade) Value(class uint8, col, row int) uint8 {
	if class == proto.CSky || class >= proto.NClasses {
		if slot := sh.Sky[row][col&1]; slot != 0 {
			return slot
		}
		return White // (no sky under the horizon, or on the map)
	}
	fill := Fills[class]
	if fill.Kind != 0 && ibmpc.Noise[fill.Kind-1][(col+int(ibmpc.RowOff[row&63]))&63] != 0 {
		return fill.Grain
	}
	return fill.Slot
}

// Screen is a whole screen: a value a pixel, a palette a line.
type Screen struct {
	Val  []uint8 // Wide * High
	Line [High]uint8
	Pal  [Palettes]Palette
}

// NewScreen is a black screen with the words' palette.
func NewScreen() *Screen {
	scr := &Screen{Val: make([]uint8, Wide*High)}
	for row := PicH; row < High; row++ {
		scr.Line[row] = WordPal
	}
	scr.Pal[WordPal] = WordsPalette
	return scr
}

// Picture puts a picture of classes on it.
func (scr *Screen) Picture(pix []uint8, horizon, kind int) {
	shade := NewShade(horizon, kind)
	copy(scr.Pal[:], shade.Pal[:])
	copy(scr.Line[:], shade.Line[:])
	for row := 0; row < PicH; row++ {
		for col := 0; col < Wide; col++ {
			scr.Val[row*Wide+col] = shade.Value(pix[row*Wide+col], col, row)
		}
	}
}

// Bytes is the 32K at $E1/2000: the pixels, two a byte with the left one
// high; the lines' control bytes at $9D00; the palettes at $9E00.
func (scr *Screen) Bytes() []byte {
	out := make([]byte, 0x8000)
	for idx, val := range scr.Val {
		out[idx/2] |= val << (4 - 4*uint(idx&1))
	}
	copy(out[0x7D00:], scr.Line[:])
	for idx, pal := range scr.Pal {
		for slot, val := range pal {
			at := 0x7E00 + idx*32 + slot*2
			out[at], out[at+1] = uint8(val), uint8(val>>8)
		}
	}
	return out
}

// Colours counts the different colours on the screen.
func (scr *Screen) Colours() int {
	seen := map[RGB4]bool{}
	for idx, val := range scr.Val {
		seen[scr.Pal[scr.Line[idx/Wide]][val]] = true
	}
	return len(seen)
}

// Image is the screen's rows from..to-1, each pixel wide by tall (5 by 6
// is its shape on a 4:3 tube).
func (scr *Screen) Image(from, upto, wide, tall int) *image.RGBA {
	img := image.NewRGBA(image.Rect(0, 0, Wide*wide, (upto-from)*tall))
	for row := 0; row < (upto-from)*tall; row++ {
		line := from + row/tall
		pal := &scr.Pal[scr.Line[line]]
		for col := 0; col < Wide*wide; col++ {
			img.SetRGBA(col, row, pal[scr.Val[line*Wide+col/wide]].RGBA())
		}
	}
	return img
}
