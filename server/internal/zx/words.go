package zx

import (
	_ "embed"
	"image"
	"image/color"
)

// The words: a row over the picture and six under it, 32 letters each, as
// src/play.c writes them for a screen of 32 columns. Each row has its own
// colour on black; the row over the picture is white on blue.
const (
	HudRows = 6
	HudTop  = PicY/Cell + PicR // the screen's row the first under the picture is on
)

// HudAttr is each row's attribute: the hole, then whose shot it is, how far
// and from what, the club, the green's fall, what the last shot did, and
// the keys.
var HudAttr = [1 + HudRows]byte{
	Attr(White, Blue), Attr(Yellow, Black), Attr(White, Black), Attr(Cyan, Black),
	Attr(Yellow, Black), Attr(White, Black), Attr(Green, Black),
}

//go:embed font8.bin
var font8 []byte

// Font is the letters, eight bytes each: codes 20H to 5FH, then the arrows
// up, down, left and right (codes 1CH to 1FH in the game's text).
var Font = font8

// Glyph is a letter's eight bytes.
func Glyph(code byte) []byte {
	if code >= 'a' && code <= 'z' {
		code -= 0x20
	}
	idx := 0
	switch {
	case code >= 0x20 && code < 0x60:
		idx = int(code) - 0x20
	case code >= 0x1C && code < 0x20:
		idx = 64 + int(code) - 0x1C
	}
	return Font[idx*8 : idx*8+8]
}

// Text writes str on a row of the screen from a column.
func (scr *Screen) Text(row, col int, str string) {
	for idx := 0; idx < len(str) && col+idx < Cols; idx++ {
		for line, bits := range Glyph(str[idx]) {
			scr.Bits[(row*Cell+line)*Cols+col+idx] = bits
		}
	}
}

// Row clears a row of the screen and gives it an attribute.
func (scr *Screen) Row(row int, attr byte) {
	for line := 0; line < Cell; line++ {
		for col := 0; col < Cols; col++ {
			scr.Bits[(row*Cell+line)*Cols+col] = 0
		}
	}
	for col := 0; col < Cols; col++ {
		scr.Attr[row*Cols+col] = attr
	}
}

// Hud writes a row of the words about a shot: 0 over the picture, 1 to 6
// under it.
func (scr *Screen) Hud(row int, str string) {
	spot := 0
	if row > 0 {
		spot = HudTop + row - 1
	}
	scr.Row(spot, HudAttr[row])
	scr.Text(spot, 0, str)
}

// Colours is the ULA's eight, not BRIGHT and BRIGHT, as a PAL set shows
// them (the FujiNet Go desktop's palette).
func Colours(hue int, bright bool) color.RGBA {
	level := uint8(0xD7)
	if bright {
		level = 0xFF
	}
	out := color.RGBA{A: 255}
	if hue&1 != 0 {
		out.B = level
	}
	if hue&2 != 0 {
		out.R = level
	}
	if hue&4 != 0 {
		out.G = level
	}
	return out
}

// Image is lines first to last of the screen, a pixel `wide` by `tall`,
// with `edge` pixels of the border around it.
func (scr *Screen) Image(first, last, wide, tall, edge int) *image.RGBA {
	img := image.NewRGBA(image.Rect(0, 0, (Wide+2*edge)*wide, (last-first+1+2*edge)*tall))
	for row := 0; row < img.Rect.Dy(); row++ {
		for col := 0; col < img.Rect.Dx(); col++ {
			hue := Colours(scr.Border, false)
			across, line := col/wide-edge, row/tall-edge+first
			if across >= 0 && across < Wide && line >= first && line <= last {
				attr := scr.Attr[line/Cell*Cols+across/Cell]
				pick := Paper(attr)
				if scr.Bits[line*Cols+across/8]>>(7-across&7)&1 != 0 {
					pick = Ink(attr)
				}
				hue = Colours(pick, attr&Bright != 0)
			}
			img.SetRGBA(col, row, hue)
		}
	}
	return img
}
