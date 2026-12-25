package vcs

import (
	"image"
)

// The whole screen, in scanlines: the picture, the lines in which the
// client hands the frame to the cartridge's kernel, and two rows of words.
const (
	PicLines    = PicH * RowLines
	SeamLines   = 7  // black, between the picture and the words
	WordLines   = 14 // a row of words: a line over its twelve and one under
	WordsLeft   = 8  // the first letter's colour clock; a letter is four apart
	ScreenLines = PicLines + SeamLines + WordRows*WordLines + 2
)

// LowHues are the colours the missiles take in the third zone, where the
// players' colours are the golfer's: the pole's and the ball's (0: as
// above). The fine golfer is both players, so both; the wide one is
// player 0, whose missile is the pole.
type LowHues struct{ Pole, Dot uint8 }

// low says what the third zone does to the missiles' colours for the
// golfer standing there.
func (scr *Screen) low() LowHues {
	if scr.Golfer.Wide == 0 {
		return LowHues{}
	}
	var hue uint8
	for row := ZoneLow; row < PicH; row++ {
		if scr.Golfer.Bits[row] != 0 {
			hue = scr.Golfer.Hue[row]
		}
	}
	if scr.Golfer.Span == 16 {
		return LowHues{Pole: hue, Dot: hue}
	}
	return LowHues{Pole: hue}
}

// When in a row the kernel writes what moves (tools/a26/mkkern.py holds
// its stores to these cycles). A store to a player or a missile that
// completes on cycle c of a line changes it from colour clock 3c+1-68 of
// that line on (the playfield's and the colours' take a clock more).
//
// The dot's missile is written late in a row's first line: left of
// DotLate the dot is a scanline lower than its rows. The flag's player is
// written late in a row's second line, for the row after: right of
// FlagLate the flag is a scanline higher than its rows. The pole's missile
// is written in the blank, and the golfer's players where he is not: on
// their rows.
//
// The row above the third zone is where player 0 takes the golfer's colour
// for it, on cycle 72 of that row's first line (a colour's store shows a
// clock later than a missile's): the dot, its missile, has the colour from
// LowLate of that line on. (With the gauge up the dot is its mark, which
// stays above.)
const (
	DotLate  = 3*63 + 1 - 68
	FlagLate = 3*58 + 1 - 68
	LowLate  = 3*72 + 2 - 68
)

// Codes is the screen as the television shows it: a colour register value
// for each colour clock of each scanline. font is the kernel's letters;
// with none the rows of words are bars of their colours.
func (scr *Screen) Codes(font *Font) []uint8 {
	codes := make([]uint8, Clocks*ScreenLines)
	low := scr.low()
	var none Thing
	for row := 0; row < PicH; row++ {
		for half := 0; half < RowLines; half++ {
			line := codes[(row*RowLines+half)*Clocks : (row*RowLines+half+1)*Clocks]
			for clock := range line {
				line[clock] = scr.Rows[row][RowBack]
				if Lit(&scr.Rows[row], clock/PixClocks) {
					line[clock] = scr.Rows[row][RowInk]
				}
			}
			// player 1 and its missile are behind player 0 and its own: the
			// flag (and the ball at rest, the golfer's right half's), the pole
			if half == 0 || row+1 >= PicH {
				scr.thing(line, row, &scr.Flag, 0, 0, Clocks)
			} else {
				scr.thing(line, row, &scr.Flag, 0, 0, FlagLate)
				scr.thing(line, row+1, &scr.Flag, 0, FlagLate, Clocks)
			}
			scr.thing(line, row, &scr.Rest, 0, 0, Clocks)
			if scr.PoleWide > 0 && scr.Rows[row][RowLeft0]&PoleBit != 0 {
				hue := uint8(FlagRed)
				if row >= ZoneLow && low.Pole != 0 {
					hue = low.Pole
				}
				for clock := scr.PoleLeft; clock < scr.PoleLeft+scr.PoleWide && clock < Clocks; clock++ {
					line[clock] = Code(scr.Tele, hue)
				}
			}
			// player 0 and its missile: the gauge, the dot, the golfer. The
			// gauge's colour is loaded late in a row's first line, when the
			// beam is past it: that line has the row above's
			if half == 0 && row > 0 && scr.Gauge.Wide != 0 {
				scr.thing(line, row, &scr.Gauge, GaugeHue(row-1), 0, Clocks)
			} else {
				scr.thing(line, row, &scr.Gauge, 0, 0, Clocks)
			}
			dot := uint8(0)
			seam := row == ZoneLow-1 && scr.Gauge.Wide == 0
			if row >= ZoneLow || seam && half == 1 {
				dot = low.Dot
			}
			if half == 1 {
				scr.thing(line, row, &scr.Dot, dot, 0, Clocks)
			} else {
				before := &none
				if row > 0 {
					before = &scr.Dot
				}
				scr.thing(line, max(row-1, 0), before, dot, 0, DotLate)
				if seam {
					scr.thing(line, row, &scr.Dot, 0, DotLate, LowLate)
					scr.thing(line, row, &scr.Dot, low.Dot, LowLate, Clocks)
				} else {
					scr.thing(line, row, &scr.Dot, dot, DotLate, Clocks)
				}
			}
			scr.thing(line, row, &scr.Golfer, 0, 0, Clocks)
		}
	}
	for row := range scr.Words {
		words := &scr.Words[row]
		first := PicLines + SeamLines + row*WordLines
		for num := 0; num < WordLines; num++ {
			line := codes[(first+num)*Clocks : (first+num+1)*Clocks]
			for clock := WordsLeft; clock < WordsLeft+4*WordCols; clock++ {
				line[clock] = Code(scr.Tele, words.Back)
			}
			if num < 1 || num > GlyphLines || font == nil {
				continue
			}
			for col, chr := range words.Text {
				left := WordsLeft + 4*col
				bits, span := font.glyph(chr)[num-1], 3
				if chr >= ArrowCode && chr < ArrowCode+8 && col&1 == 0 {
					glyph := Arrow(int(chr - ArrowCode))
					bits, span = glyph[num-1], 7
				}
				for pix := 0; pix < span; pix++ {
					if bits>>(span-1-pix)&1 != 0 {
						line[left+pix] = Code(scr.Tele, words.Ink)
					}
				}
			}
		}
	}
	return codes
}

// thing draws a row of a thing over a scanline, between colour clocks from
// and upto; hue, if not 0, in place of the thing's own.
func (scr *Screen) thing(line []uint8, row int, thing *Thing, hue uint8, from, upto int) {
	if thing.Wide == 0 || thing.Bits[row] == 0 {
		return
	}
	if hue == 0 {
		hue = thing.Hue[row]
	}
	for bit := 0; bit < thing.Span; bit++ {
		if thing.Bits[row]>>(thing.Span-1-bit)&1 == 0 {
			continue
		}
		for clock := thing.Left + bit*thing.Wide; clock < thing.Left+(bit+1)*thing.Wide; clock++ {
			if clock >= from && clock < upto && clock >= 0 && clock < Clocks {
				line[clock] = Code(scr.Tele, hue)
			}
		}
	}
}

// Image paints scanlines first to last of the screen as a television shows
// them: a colour clock `wide` screen pixels by a scanline `tall` (5 by 3 is
// near their shape), inside a black edge.
func (scr *Screen) Image(font *Font, first, last, wide, tall, edge int) *image.RGBA {
	codes := scr.Codes(font)
	img := image.NewRGBA(image.Rect(0, 0, Clocks*wide+2*edge, (last-first+1)*tall+2*edge))
	for spot := 3; spot < len(img.Pix); spot += 4 {
		img.Pix[spot] = 255
	}
	for line := first; line <= last; line++ {
		for clock := 0; clock < Clocks; clock++ {
			colour := RGB(scr.Tele, codes[line*Clocks+clock])
			for down := 0; down < tall; down++ {
				for across := 0; across < wide; across++ {
					img.SetRGBA(edge+clock*wide+across, edge+(line-first)*tall+down, colour)
				}
			}
		}
	}
	return img
}
