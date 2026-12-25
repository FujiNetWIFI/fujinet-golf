// Package nes is the NES client's screen, kept where the server's tools can
// use it: each class's colour, what stands and moves on the picture, the
// swing gauge, the golfer and the words. refview's pictures are drawn with
// it and the client's tables are to be written from it, so the reference
// and the machine show the same.
//
// The picture is 32 by 18 tiles, each its own, so any pixel can be set; a
// block of two by two tiles has one of four palettes (the server's tile
// family chooses them). What moves is sprites, eight by eight pixels of
// three colours, and no line has more than eight of them. The words are
// under the picture, after a gap in which the palettes change.
package nes

import (
	"image"
	"image/color"

	"fujigolf/internal/proto"
)

// The screen. A television shows about lines 8 to 231.
const (
	Wide    = 256
	High    = 240
	PicW    = 256
	PicH    = 144
	PicY    = 16 // the picture's first line
	Block   = 16 // the pixels of a side that share a palette
	Tile    = 8
	HudRow  = 21 // the first row of words
	HudRows = 7
	PerLine = 8 // the sprites a line can show
	Scene   = 2048
)

// Colour is each class's, a number of the picture chip's.
var Colour = [proto.NClasses]uint8{
	proto.CSky: 0x21, proto.CRough: 0x1A, proto.CFairway: 0x2A, proto.CGreen: 0x3A, proto.CSand: 0x37,
	proto.CWater: 0x12, proto.CLeaf: 0x0A, proto.CDark: 0x0F, proto.CTrunk: 0x07, proto.CCup: 0x0F,
}

// The sprites' palettes. The third colour of Golf2 is the shirt of whose
// shot it is.
const (
	Things = iota // the ball, its shadow, the pin, the aim mark; the gauge over 100%
	Gauge         // the gauge
	Golf1         // the golfer's head and legs; the gauge under the line
	Golf2         // his shirt and arms
)

var Sprites = [4][3]uint8{
	Things: {0x30, 0x0F, 0x16},
	Gauge:  {0x30, 0x0F, 0x2A},
	Golf1:  {0x30, 0x02, 0x36},
	Golf2:  {0x16, 0x02, 0x36},
}

// Shirts is each seat's colour: his shirt and his row on the scorecard.
var Shirts = [8]uint8{0x16, 0x11, 0x28, 0x14, 0x2C, 0x27, 0x10, 0x25}

// The words' two palettes: the row of the hole, white on blue, with whose
// shot it is; and the rest.
var Words = [2][3]uint8{{0x30, 0x28, 0x11}, {0x30, 0x2C, 0x2A}}

// Palette is the picture chip's 64 colours as an NTSC set shows them.
var Palette = [64]uint32{
	0x666666, 0x002A88, 0x1412A7, 0x3B00A4, 0x5C007E, 0x6E0040, 0x6C0600, 0x561D00,
	0x333500, 0x0B4800, 0x005200, 0x004F08, 0x00404D, 0x000000, 0x000000, 0x000000,
	0xADADAD, 0x155FD9, 0x4240FF, 0x7527FE, 0xA01ACC, 0xB71E7B, 0xB53120, 0x994E00,
	0x6B6D00, 0x388700, 0x0C9300, 0x008F32, 0x007C8D, 0x000000, 0x000000, 0x000000,
	0xFFFEFF, 0x64B0FF, 0x9290FF, 0xC676FF, 0xF36AFF, 0xFE6ECC, 0xFE8170, 0xEA9E22,
	0xBCBE00, 0x88D800, 0x5CE430, 0x45E082, 0x48CDDE, 0x4F4F4F, 0x000000, 0x000000,
	0xFFFEFF, 0xC0DFFF, 0xD3D2FF, 0xE8C8FF, 0xFBC2FF, 0xFEC4EA, 0xFECCC5, 0xF7D8A5,
	0xE4E594, 0xCFEF96, 0xBDF4AB, 0xB3F3CC, 0xB5EBF2, 0xB8B8B8, 0x000000, 0x000000,
}

// A Sprite is eight by eight pixels: 0 clear, else a colour of its palette
// (1 to 3).
type Sprite struct {
	X, Y int // on the screen
	Pal  int
	Art  [Tile][Tile]uint8
}

// Screen is what the set shows: a colour a pixel, and the sprites, the
// first of them in front.
type Screen struct {
	Back    [High][Wide]uint8
	Sprites []Sprite
	Shirt   uint8
}

func NewScreen() *Screen {
	scr := &Screen{Shirt: Shirts[0]}
	for line := range scr.Back {
		for col := range scr.Back[line] {
			scr.Back[line][col] = 0x0F
		}
	}
	return scr
}

// Picture puts a decoded scene's classes on the screen.
func (scr *Screen) Picture(pix []uint8) {
	for idx, class := range pix {
		scr.Back[PicY+idx/PicW][idx%PicW] = Colour[class]
	}
}

// Crowd is the most sprites any line has.
func (scr *Screen) Crowd() (most int) {
	for line := 0; line < High; line++ {
		num := 0
		for _, spr := range scr.Sprites {
			if line >= spr.Y && line < spr.Y+Tile {
				num++
			}
		}
		most = max(most, num)
	}
	return
}

// Show is the colours of the whole screen, the sprites on it. A line's
// ninth sprite and those after it are not there, as on the machine, and
// under the picture there are none.
func (scr *Screen) Show() [High][Wide]uint8 {
	out := scr.Back
	for line := range out {
		var shown []*Sprite
		for idx := range scr.Sprites {
			spr := &scr.Sprites[idx]
			if line < PicY+PicH && line >= spr.Y && line < spr.Y+Tile && len(shown) < PerLine {
				shown = append(shown, spr)
			}
		}
		for num := len(shown) - 1; num >= 0; num-- {
			spr := shown[num]
			for col, ink := range spr.Art[line-spr.Y] {
				if spot := spr.X + col; ink != 0 && spot >= 0 && spot < Wide {
					hue := Sprites[spr.Pal][ink-1]
					if spr.Pal == Golf2 && ink == 1 {
						hue = scr.Shirt
					}
					out[line][spot] = hue
				}
			}
		}
	}
	return out
}

// Image is lines first to last as a television shows them: its pixels are
// eight wide by seven high. `tall` is a line's height.
func (scr *Screen) Image(first, last, tall int) *image.RGBA {
	shown := scr.Show()
	wide := Wide * tall * 8 / 7
	img := image.NewRGBA(image.Rect(0, 0, wide, (last-first+1)*tall))
	for row := 0; row < img.Rect.Dy(); row++ {
		for col := 0; col < wide; col++ {
			hue := Palette[shown[first+row/tall][col*Wide/wide]&63]
			img.SetRGBA(col, row, color.RGBA{uint8(hue >> 16), uint8(hue >> 8), uint8(hue), 255})
		}
	}
	return img
}
