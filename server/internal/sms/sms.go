// Package sms is the Master System client's screen, kept where the server's
// tools can use it: each class's colours, what stands and moves on the
// picture, the swing gauge, the golfer and the words. refview's pictures
// are drawn with it and the client's tables are to be written from it, so
// the reference and the machine show the same.
//
// The picture is 32 by 17 tiles of sixteen colours, any colour on any
// pixel. The chip's memory cannot hold that many tiles, but a picture is
// mostly plain ground: its cells share their tiles (Count says how many it
// takes). What moves is sprites, eight by eight pixels of
// fifteen colours, and no line has more than eight of them.
package sms

import (
	"image"
	"image/color"

	"fujigolf/internal/proto"
)

// The screen: a row of words, the picture, six rows of words.
const (
	Wide    = 256
	High    = 192
	PicW    = 256
	PicH    = 136
	PicY    = 8 // the picture's first line
	Tile    = 8
	HudRow  = 18 // the first row of words under the picture
	HudRows = 6
	PerLine = 8 // the sprites a line can show
	Scene   = 2048
)

// The picture's palette. A colour is the chip's own number: two bits each
// of blue, green and red, red the lowest.
const (
	backDark = iota
	backSky
	backRough
	backFairway
	backGreen
	backSand
	backWater
	backLeaf
	backTrunk
	backKeys // the words' green, in no picture
)

func hue(red, green, blue uint8) uint8 { return red | green<<2 | blue<<4 }

var Back = [16]uint8{
	backDark: hue(0, 0, 0), backSky: hue(1, 3, 3), backRough: hue(0, 2, 0), backFairway: hue(1, 3, 1),
	backGreen: hue(2, 3, 1), backSand: hue(3, 3, 2), backWater: hue(0, 1, 3), backLeaf: hue(0, 1, 0),
	backTrunk: hue(1, 1, 0), backKeys: hue(0, 3, 0),
}

// Ink is each class's colour, a number of Back: one each, with no grain and
// no shades (the user's choice of three looks).
var Ink = [proto.NClasses]uint8{
	proto.CSky: backSky, proto.CRough: backRough, proto.CFairway: backFairway, proto.CGreen: backGreen,
	proto.CSand: backSand, proto.CWater: backWater, proto.CLeaf: backLeaf, proto.CDark: backDark,
	proto.CTrunk: backTrunk, proto.CCup: backDark,
}

// The sprites' palette, which the words use too: tiles may take either, so
// a letter whose ink is 1 is white in this one and the picture's sky in the
// other, and one whose ink is 9 is yellow or green (words.go).
const (
	Clear = iota
	White
	Black
	Red
	Green
	Blue
	SkinDim
	Cyan
	Skin
	Yellow
	Shirt // the colour of whose shot it is
	ShirtDim
	Navy
	NavyDim
	Grey
	HeadRow // the paper of the hole's row of words
)

var Front = [16]uint8{
	White: hue(3, 3, 3), Black: hue(0, 0, 0), Red: hue(3, 0, 0), Green: hue(0, 3, 0), Blue: hue(0, 1, 3),
	Yellow: hue(3, 3, 0), Cyan: hue(1, 3, 3), Skin: hue(3, 2, 1), SkinDim: hue(2, 1, 0),
	Shirt: hue(3, 0, 0), ShirtDim: hue(2, 0, 0), Navy: hue(1, 1, 2), NavyDim: hue(0, 0, 1),
	Grey: hue(2, 2, 2), HeadRow: hue(0, 0, 2),
}

// Shirts is each seat's two colours: his shirt, and the shade on it.
var Shirts = [8][2]uint8{
	{hue(3, 0, 0), hue(2, 0, 0)}, {hue(0, 1, 3), hue(0, 0, 2)}, {hue(3, 3, 0), hue(2, 2, 0)}, {hue(3, 0, 3), hue(2, 0, 2)},
	{hue(0, 3, 3), hue(0, 2, 2)}, {hue(3, 2, 0), hue(2, 1, 0)}, {hue(3, 3, 3), hue(2, 2, 2)}, {hue(3, 2, 3), hue(2, 1, 2)},
}

// A Sprite is eight by eight pixels of Front's colours, 0 clear.
type Sprite struct {
	X, Y int // on the screen
	Art  [Tile][Tile]uint8
}

// Screen is what the set shows: the chip's colour a pixel, and the
// sprites, the first of them in front.
type Screen struct {
	Dots    [High][Wide]uint8
	Sprites []Sprite
	Seat    int
	Tiles   int // different ones in the picture
}

func NewScreen() *Screen { return &Screen{} }

// Inks is a decoded scene as numbers of Back.
func Inks(pix []uint8) []uint8 {
	inks := make([]uint8, len(pix))
	for idx, class := range pix {
		inks[idx] = Ink[class]
	}
	return inks
}

// Count is how many different tiles a picture of inks takes.
func Count(inks []uint8) int {
	seen := map[[Tile * Tile]uint8]bool{}
	for top := 0; top+Tile <= len(inks)/PicW; top += Tile {
		for left := 0; left < PicW; left += Tile {
			var cell [Tile * Tile]uint8
			for line := 0; line < Tile; line++ {
				copy(cell[line*Tile:], inks[(top+line)*PicW+left:][:Tile])
			}
			seen[cell] = true
		}
	}
	return len(seen)
}

// Picture puts a decoded scene on the screen.
func (scr *Screen) Picture(pix []uint8) {
	inks := Inks(pix)
	scr.Tiles = Count(inks)
	for idx, ink := range inks {
		scr.Dots[PicY+idx/PicW][idx%PicW] = Back[ink]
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
// ninth sprite and those after it are not there, as on the machine.
func (scr *Screen) Show() [High][Wide]uint8 {
	out := scr.Dots
	front := Front
	front[Shirt], front[ShirtDim] = Shirts[scr.Seat&7][0], Shirts[scr.Seat&7][1]
	for line := range out {
		var shown []*Sprite
		for idx := range scr.Sprites {
			if spr := &scr.Sprites[idx]; line >= spr.Y && line < spr.Y+Tile && len(shown) < PerLine {
				shown = append(shown, spr)
			}
		}
		for num := len(shown) - 1; num >= 0; num-- {
			for col, ink := range shown[num].Art[line-shown[num].Y] {
				if spot := shown[num].X + col; ink != Clear && spot >= 0 && spot < Wide {
					out[line][spot] = front[ink]
				}
			}
		}
	}
	return out
}

// Colour is one of the chip's 64 as a television shows it.
func Colour(num uint8) color.RGBA {
	return color.RGBA{(num & 3) * 85, (num >> 2 & 3) * 85, (num >> 4 & 3) * 85, 255}
}

// Image is lines first to last as a television shows them: its pixels are
// eight wide by seven high. `tall` is a line's height.
func (scr *Screen) Image(first, last, tall int) *image.RGBA {
	shown := scr.Show()
	wide := Wide * tall * 8 / 7
	img := image.NewRGBA(image.Rect(0, 0, wide, (last-first+1)*tall))
	for row := 0; row < img.Rect.Dy(); row++ {
		for col := 0; col < wide; col++ {
			img.SetRGBA(col, row, Colour(shown[first+row/tall][col*Wide/wide]))
		}
	}
	return img
}
