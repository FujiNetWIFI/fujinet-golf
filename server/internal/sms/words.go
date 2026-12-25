package sms

import _ "embed"

// Letters is the client's 64 letters, from 20H; the arrows are where [ to ^
// would be, which it has not.
func Letters() (font []byte) {
	for code := byte(0x20); code < 0x60; code++ {
		if code >= '[' && code <= '^' {
			font = append(font, arrows[code-'['][:]...)
		} else {
			font = append(font, glyph(code)...)
		}
	}
	return
}

// Font is the letters: 96 of eight rows from 20H, the leftmost pixel the
// high bit.
//
//go:embed namco.bin
var Font []byte

// arrows: up, down, left, right (codes 1CH to 1FH in the game's text)
var arrows = [4][8]byte{
	{0x18, 0x3C, 0x7E, 0x18, 0x18, 0x18, 0x18, 0x00}, {0x18, 0x18, 0x18, 0x18, 0x7E, 0x3C, 0x18, 0x00},
	{0x10, 0x30, 0x7E, 0xFE, 0x7E, 0x30, 0x10, 0x00}, {0x10, 0x18, 0xFC, 0xFE, 0xFC, 0x18, 0x10, 0x00},
}

func glyph(code byte) []byte {
	if code >= 'a' && code <= 'z' {
		code -= 32
	}
	if code >= 0x1C && code < 0x20 {
		return arrows[code-0x1C][:]
	}
	if code < 0x20 || code > '_' || code > 'Z' && code < '_' {
		code = '?'
	}
	return Font[int(code-0x20)*8 : int(code-0x20)*8+8]
}

// The words' tiles are in forms: an ink and a paper, numbers of a palette;
// and each row of words is a form in one of the two palettes.
var (
	Forms    = [3][2]uint8{{White, Clear}, {Yellow, Clear}, {White, HeadRow}}
	RowForms = [HudRows + 1][2]uint8{{2, 1}, {1, 1}, {0, 1}, {0, 0}, {0, 1}, {0, 1}, {1, 0}}
)

// A row's ink and paper as they show: the hole white on blue; whose shot
// yellow, how far white, the club cyan, the green's fall and what the last
// shot did white, the keys green.
func rowInk(row int) (ink, paper uint8) {
	form, pal := Forms[RowForms[row][0]], Back
	if RowForms[row][1] == 1 {
		pal = Front
	}
	return pal[form[0]], pal[form[1]]
}

// Hud writes a row of words: row 0 over the picture, 1 to 6 under it.
func (scr *Screen) Hud(row int, text string) {
	top := 0
	if row > 0 {
		top = (HudRow + row - 1) * Tile
	}
	ink, paper := rowInk(row)
	for col := 0; col < Wide; col++ {
		code := byte(' ')
		if col/8 < len(text) {
			code = text[col/8]
		}
		for line, bits := range glyph(code) {
			scr.Dots[top+line][col] = paper
			if bits>>(7-col&7)&1 != 0 {
				scr.Dots[top+line][col] = ink
			}
		}
	}
}

// The screens of words have the chip's tiles to themselves: six forms of the
// letters, the first five an ink on black, the last black on white, and
// colours of their own.
var (
	TextForms = [6][2]uint8{{1, 0}, {2, 0}, {3, 0}, {4, 0}, {5, 0}, {0, 1}}
	TextPal   = [2][16]uint8{
		{0, hue(3, 3, 3), hue(3, 3, 0), hue(1, 3, 3), hue(3, 0, 3), hue(3, 2, 3)},
		{0, hue(2, 2, 2), hue(3, 0, 0), hue(1, 2, 3), hue(3, 2, 0), 0},
	}
	// TextRows is each kind of row (scr.h's PAL_*: text, title, heading,
	// chosen, dim; then the eight seats): its form, its palette.
	TextRows = [13][2]uint8{{0, 0}, {1, 0}, {2, 0}, {5, 0}, {0, 1},
		{1, 1}, {2, 1}, {1, 0}, {3, 0}, {2, 0}, {3, 1}, {0, 0}, {4, 0}}
)

// Code is a character's place among the 64 letters.
func Code(char byte) byte {
	if char >= 'a' && char <= 'z' {
		char -= 32
	}
	if char >= 0x1C && char < 0x20 {
		return char - 0x1C + '[' - 0x20
	}
	if char < 0x20 || char > '_' || char > 'Z' && char < '_' {
		char = '?'
	}
	return char - 0x20
}
