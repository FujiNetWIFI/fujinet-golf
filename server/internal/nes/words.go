package nes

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

// a row's palette, ink and paper: the hole white on blue, whose shot
// yellow, how far white, the club cyan, the green's fall and what the last
// shot did white, the keys green
var rowInk = [HudRows][2]uint8{
	{Words[0][0], Words[0][2]}, {Words[0][1], 0x0F}, {Words[0][0], 0x0F}, {Words[1][1], 0x0F},
	{Words[1][0], 0x0F}, {Words[1][0], 0x0F}, {Words[1][2], 0x0F},
}

// Hud writes a row of the words under the picture.
func (scr *Screen) Hud(row int, text string) {
	for col := 0; col < Wide; col++ {
		code := byte(' ')
		if col/8 < len(text) {
			code = text[col/8]
		}
		art := glyph(code)
		for line, bits := range art {
			hue := rowInk[row][1]
			if bits>>(7-col&7)&1 != 0 {
				hue = rowInk[row][0]
			}
			scr.Back[(HudRow+row)*8+line][col] = hue
		}
	}
}
