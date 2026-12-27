package apple2gs

import "fujigolf/internal/ibmpc"

// The words' palette's slots, under the picture and on the text screens.
// On a text screen a line's palette is one of 0-14: the same slots, but the
// paper and the bars are a step further down a ramp in each.
const (
	Paper  = 0
	Ink    = 1
	Gold   = 2 // titles and heads
	Grey   = 3 // what is not in use
	Bar    = 4 // the row that is picked
	Shadow = 5 // the dark at a letter's right and foot
	Band   = 6 // a title's bar
	Seat0  = 7 // the seats' colours: 7-14
)

var seatInk = [8]RGB4{0xF76, 0x7CF, 0xFD5, 0x8E6, 0xF9D, 0xFA4, 0x6EC, 0xBAF}

// the paper's ends, top and bottom of a text screen; a bar's; a title's
const (
	paperTop, paperEnd = 0x0A3A66, 0x0C2A18
	barTop, barEnd     = 0x2F8A52, 0x1F7A3A
	bandTop, bandEnd   = 0x14508C, 0x126038
)

func words(part int) Palette {
	pal := Palette{Paper: mix(paperTop, paperEnd, part), Ink: 0xFFF, Gold: 0xFD4, Grey: 0x798,
		Bar: mix(barTop, barEnd, part), Shadow: 0x011, Band: mix(bandTop, bandEnd, part), White: 0xFFF}
	for idx, val := range seatInk {
		pal[Seat0+idx] = val
	}
	return pal
}

// WordsPalette is the rows' under the picture.
var WordsPalette = func() Palette {
	pal := words(Unit)
	pal[Paper] = 0x012
	return pal
}()

// NewText is a text screen with nothing on it.
func NewText() *Screen {
	scr := &Screen{Val: make([]uint8, Wide*High)}
	for idx := 0; idx < PicPals; idx++ {
		scr.Pal[idx] = words(idx * Unit / (PicPals - 1))
	}
	scr.Pal[WordPal] = WordsPalette
	for row := range scr.Line {
		level := row * 4 * (PicPals - 1) / (High - 1)
		pal := level >> 2
		if level&3 > order[row&3] {
			pal++
		}
		scr.Line[row] = uint8(pal)
	}
	return scr
}

// The kinds of row (src/platform-specific/scr.h's PAL_*).
const (
	RowText = iota
	RowTitle
	RowHead
	RowPick
	RowDim
	RowSeat // + the seat
)

// RowInks is a kind of row's ink and paper.
func RowInks(kind int) (ink, paper uint8) {
	switch kind {
	case RowText:
		return Ink, Paper
	case RowTitle:
		return Gold, Band
	case RowHead:
		return Gold, Paper
	case RowPick:
		return Ink, Bar
	case RowDim:
		return Grey, Paper
	}
	return uint8(Seat0 + (kind-RowSeat)&7), Paper
}

// Arrows is the game's arrows, codes $1C-$1F: up, down, left, right.
var Arrows = [4][8]uint8{
	{0x10, 0x38, 0x7C, 0xFE, 0x38, 0x38, 0x38, 0x00},
	{0x38, 0x38, 0x38, 0xFE, 0x7C, 0x38, 0x10, 0x00},
	{0x10, 0x30, 0x7E, 0xFE, 0x7E, 0x30, 0x10, 0x00},
	{0x10, 0x18, 0xFC, 0xFE, 0xFC, 0x18, 0x10, 0x00},
}

// Glyph is a letter's eight rows, the leftmost pixel the high bit.
func Glyph(letter uint8) (rows [8]uint8) {
	if letter >= 0x1C && letter < 0x20 {
		return Arrows[letter-0x1C]
	}
	if letter < 0x20 || letter > 0x7F {
		letter = '?'
	}
	copy(rows[:], ibmpc.Font[int(letter-0x20)*8:])
	return rows
}

// Letters writes text from line top (a screen line) and a column of
// letters; a letter's shadow stays in its own cell.
func (scr *Screen) Letters(top, col int, text string, ink, paper uint8) {
	for idx := 0; idx < len(text); idx++ {
		letter := text[idx]
		if letter >= 'a' && letter <= 'z' {
			letter -= 32
		}
		glyph := Glyph(letter)
		var above uint8
		for row, bits := range glyph {
			shade := above >> 1
			above = bits
			for bit := 0; bit < 8; bit++ {
				val := paper
				if shade>>(7-uint(bit))&1 != 0 {
					val = Shadow
				}
				if bits>>(7-uint(bit))&1 != 0 {
					val = ink
				}
				if at := (top+row)*Wide + (col+idx)*8 + bit; (col+idx)*8+bit < Wide && at < len(scr.Val) {
					scr.Val[at] = val
				}
			}
		}
	}
}

// TextTop is a text screen's first line: 24 rows of letters, four lines
// over them and four under.
const TextTop = 4

// Row writes a whole row of a text screen.
func (scr *Screen) Row(row, kind int, text string) {
	ink, paper := RowInks(kind)
	for idx := (TextTop + row*8) * Wide; idx < (TextTop+row*8+8)*Wide; idx++ {
		scr.Val[idx] = paper
	}
	scr.Letters(TextTop+row*8, 0, text, ink, paper)
}

// WordInk is the colour of each row of words under the picture.
var WordInk = [WordRows]uint8{Gold, Ink, Ink, Grey}

// Words writes the rows under the picture.
func (scr *Screen) Words(lines []string) {
	for idx, line := range lines {
		if idx < WordRows {
			scr.Letters((WordRow+idx)*8, 0, line, WordInk[idx], Paper)
		}
	}
}

// Big writes letters size times as large on the picture, white with a dark
// edge all round and a red foot: the title's.
func (scr *Screen) Big(left, top, size int, text string) {
	each := func(paint func(col, row int)) {
		for idx := 0; idx < len(text); idx++ {
			for row := 0; row < 8; row++ {
				bits := ibmpc.Font[int(text[idx]-0x20)*8+row]
				for bit := 0; bit < 8; bit++ {
					if bits>>(7-uint(bit))&1 != 0 {
						paint(left+(idx*8+bit)*size, top+row*size)
					}
				}
			}
		}
	}
	each(func(col, row int) { scr.box(col-1, row-1, size+3, size+4, Black) })
	each(func(col, row int) { scr.box(col+1, row+2, size, size, Red) })
	each(func(col, row int) { scr.box(col, row, size, size, White) })
}
