// Package chf is the Fairchild Channel F client's screen, kept where the
// server's tools can use it: the console's palettes, each class's fill,
// the video memory a scene becomes, the things that stand and move on it,
// the gauge, the words, and a painter of the whole screen. The client's
// tables are written from these, so refview's pictures and the machine's
// video memory are the same pixels.
//
// The console has a bitmap of 128 by 64 pixels, two bits each, and a
// choice of four palettes for every row: a pixel's value is blue, red or
// green, or the row's own pale colour behind them (light blue, light grey
// or light green); in the fourth palette it is black behind and white in
// front. The horizon is a row, so the sky has a pale blue behind it and the
// ground a pale green, and no row of a picture needs both.
package chf

import (
	"image"
	"image/color"

	"fujigolf/internal/proto"
)

// A pixel's values.
const (
	Pale  = 0 // the row's own colour (black in the palette of words)
	Blue  = 1 // (white in the palette of words)
	Red   = 2
	Green = 3
)

// A row's palettes.
const (
	PalWords = 0 // white on black
	PalSky   = 1 // on light blue
	PalGrey  = 2 // on light grey
	PalLand  = 3 // on light green
)

// Pens is each palette's four values as MAME shows them.
var Pens = [4][4]uint32{
	{0x101010, 0xFDFDFD, 0xFDFDFD, 0xFDFDFD},
	{0xCED0FF, 0x4B3FF3, 0xFF3153, 0x02CC5D},
	{0xE0E0E0, 0x4B3FF3, 0xFF3153, 0x02CC5D},
	{0x91FFA6, 0x4B3FF3, 0xFF3153, 0x02CC5D},
}

// The video memory, and what of it a television shows.
const (
	Wide     = 128
	High     = 64
	SeenLeft = 4 // the first column and row in sight
	SeenTop  = 4
	SeenW    = 102
	SeenH    = 58

	PicLeft = SeenLeft // the picture: every column in sight, 46 rows
	PicTop  = SeenTop
	PicW    = SeenW
	PicH    = 46
	Par     = 48 // a pixel's width over its height, in 64ths
)

// Fill is how a class is painted: the value A, or A and B in a pattern four
// pixels square (Pat[row&3]'s bit 3-(col&3) set: B), counted from the
// picture's corner.
type Fill struct {
	A, B uint8
	Pat  [4]uint8
}

// At is the fill's value at a pixel of the picture.
func (f Fill) At(col, row int) uint8 {
	if f.Pat[row&3]>>(3-col&3)&1 != 0 {
		return f.B
	}
	return f.A
}

func flat(value uint8) Fill { return Fill{A: value, B: value} }

// The patterns: how much of B there is in A.
var (
	eighth = [4]uint8{0x8, 0x0, 0x2, 0x0}
	half   = [4]uint8{0xA, 0x5, 0xA, 0x5}
	most   = [4]uint8{0x7, 0xF, 0xD, 0xF}
)

// Class is each class's fill. The fairway is the ground's own colour and
// the rough the console's green; the putting surface is the fairway's
// colour with a dot in eight pixels, sand red on it by halves, and a tree
// green and blue by halves, bluer in its shade.
var Class = [proto.NClasses]Fill{
	proto.CSky:     flat(Pale),
	proto.CRough:   flat(Green),
	proto.CFairway: flat(Pale),
	proto.CGreen:   {Pale, Green, eighth},
	proto.CSand:    {Pale, Red, half},
	proto.CWater:   flat(Blue),
	proto.CLeaf:    {Green, Blue, half},
	proto.CDark:    {Green, Blue, most},
	proto.CTrunk:   {Blue, Red, half},
	proto.CCup:     flat(Blue),
}

// PuttClass is the fills of a putt's picture, which is the green nearly all
// over: there it is the plain colour, and what is around it the dotted one.
var PuttClass = func() [proto.NClasses]Fill {
	fills := Class
	fills[proto.CGreen], fills[proto.CFairway] = Class[proto.CFairway], Class[proto.CGreen]
	return fills
}()

// MapClass is the fills of the map, where a tree is a pixel or two and must
// not fall in a gap of its pattern, and what is beyond the bounds is not to
// be taken for water.
var MapClass = func() [proto.NClasses]Fill {
	fills := Class
	fills[proto.CLeaf], fills[proto.CDark] = Class[proto.CDark], Class[proto.CLeaf]
	return fills
}()

// Fills is the fills of a kind of picture.
func Fills(kind int) *[proto.NClasses]Fill {
	switch kind {
	case proto.SkPutt:
		return &PuttClass
	case proto.SkMap:
		return &MapClass
	}
	return &Class
}

// Light says whether a class is a light ground: one whose fill is mostly
// the row's pale colour.
func Light(class uint8) bool {
	switch class {
	case proto.CSky, proto.CFairway, proto.CGreen, proto.CSand:
		return true
	}
	return false
}

// Chalk is the value of the ball on a class: there is no white beside the
// colours on this machine, so it is the row's pale colour on dark ground,
// and blue on light.
func Chalk(class uint8) uint8 {
	if Light(class) {
		return Blue
	}
	return Pale
}

// Screen is the video memory (a value a pixel) and each row's palette. It
// keeps the picture's classes, which the marks on it are chosen by.
type Screen struct {
	Vram  [Wide * High]uint8
	Pal   [High]uint8
	Kind  int
	class [PicW * PicH]uint8
}

// NewScreen is a black screen.
func NewScreen() *Screen { return &Screen{} }

// Plot sets a pixel of the video memory.
func (scr *Screen) Plot(col, row int, value uint8) {
	if col >= 0 && col < Wide && row >= 0 && row < High {
		scr.Vram[row*Wide+col] = value
	}
}

// dot sets a pixel of the picture.
func (scr *Screen) dot(col, row int, value uint8) {
	if col >= 0 && col < PicW && row >= 0 && row < PicH {
		scr.Vram[(PicTop+row)*Wide+PicLeft+col] = value
	}
}

// chalk marks a pixel of the picture so that it shows on what is there.
func (scr *Screen) chalk(col, row int) {
	if col >= 0 && col < PicW && row >= 0 && row < PicH {
		scr.dot(col, row, Chalk(scr.class[row*PicW+col]))
	}
}

// RowPal is the palette of a picture's row: the sky's over the horizon
// (horizon -1: none in sight), the land's from it down, and on a map.
func RowPal(kind, horizon, row int) uint8 {
	if kind != proto.SkMap && row < horizon {
		return PalSky
	}
	return PalLand
}

// Picture puts a scene on the screen: a class a pixel, PicW by PicH.
func (scr *Screen) Picture(pix []uint8, kind, horizon int) {
	scr.Kind = kind
	copy(scr.class[:], pix)
	fills := Fills(kind)
	for row := 0; row < PicH; row++ {
		scr.Pal[PicTop+row] = RowPal(kind, horizon, row)
		for col := 0; col < PicW; col++ {
			scr.dot(col, row, fills[pix[row*PicW+col]].At(col, row))
		}
	}
	// the rows over the picture, out of sight on most televisions
	for row := 0; row < PicTop; row++ {
		scr.Pal[row] = scr.Pal[PicTop]
	}
}

// Image paints rows first to last of the screen's columns in sight as a
// television shows them: a pixel `wide` by `tall` (3 by 4 is its shape),
// with `edge` pixels of what is out of sight round it.
func (scr *Screen) Image(first, last, wide, tall, edge int) *image.RGBA {
	cols, rows := SeenW+2*edge, last-first+1
	img := image.NewRGBA(image.Rect(0, 0, cols*wide, rows*tall))
	for row := 0; row < rows; row++ {
		for col := 0; col < cols; col++ {
			from, value := SeenLeft-edge+col, uint8(0)
			if from >= 0 && from < Wide-3 { // (the last three columns hold the palette)
				value = scr.Vram[(first+row)*Wide+from]
			}
			pen := Pens[scr.Pal[first+row]][value]
			tint := color.RGBA{uint8(pen >> 16), uint8(pen >> 8), uint8(pen), 255}
			for down := 0; down < tall; down++ {
				for across := 0; across < wide; across++ {
					img.SetRGBA(col*wide+across, row*tall+down, tint)
				}
			}
		}
	}
	return img
}
