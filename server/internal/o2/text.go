package o2

import "fujigolf/internal/proto"

// A text screen -- the rooms, the waiting room, its settings, the scorecard
// -- is the four quads again, set down seven times: rows of sixteen letters
// on the rough's own green, with no picture. Two sprites help: a golf ball
// before the line that is picked, a line under a name.
const (
	TextRows  = 7
	TextPitch = 32
)

// SetNames is what the settings are called here: the longest choice has to
// stand in the same sixteen letters.
var SetNames = [proto.NSettings]string{
	proto.SetHoles: "HOLES", proto.SetPlay: "PLAY", proto.SetBots: "BOTS", proto.SetSkill: "SKILL",
	proto.SetWind: "WIND", proto.SetClock: "CLOCK", proto.SetGimme: "GIMMES", proto.SetGreens: "GREENS",
}

// BallMark is the shape of the sprite beside a row.
var BallMark = [8]uint8{0, 0, 0x0E, 0x1F, 0x1F, 0x1F, 0x0E, 0}

// TextScreen is one.
type TextScreen struct {
	Rows  [TextRows][WordCols]Letter
	Pick  int  // the row the ball is at (-1: none)
	Right bool // ...after it, not before
}

// NewText is an empty one.
func NewText() *TextScreen {
	txt := &TextScreen{Pick: -1}
	for row := range txt.Rows {
		for col := range txt.Rows[row] {
			txt.Rows[row][col] = Letter{GBlank, White}
		}
	}
	return txt
}

// ball is its sprite.
func (txt *TextScreen) ball() (out Sprite) {
	if txt.Pick >= 0 {
		out = Sprite{On: true, X: WordLeft - 10, Y: TextPitch * txt.Pick, Ink: White, Bits: BallMark}
		if txt.Right {
			out.X = WordLeft + 8*WordCols
		}
	}
	return
}

// Pixels is the whole screen, as Screen's.
func (txt *TextScreen) Pixels() []uint8 {
	out := make([]uint8, SeenW*SeenH)
	for spot := range out {
		out[spot] = DimGreen
	}
	mark := txt.ball()
	mark.draw(out, SeenW, SeenH, SeenLeft, SeenTop)
	for row, letters := range txt.Rows {
		for col, letter := range letters {
			bits := Glyph(letter.Glyph)
			for line := 0; line < charLines; line++ {
				for dot := 0; dot < 8; dot++ {
					if bits[line/2]>>(7-dot)&1 != 0 {
						out[(TextPitch*row+line+SeenTop)*SeenW+SeenLeft+WordLeft+8*col+dot] = letter.Ink
					}
				}
			}
		}
	}
	return out
}

// Wrong is Screen's.
func (txt *TextScreen) Wrong(have []uint8) (count int, where string) {
	return wrong(txt.Pixels(), have)
}

// letters is each glyph's letter (% for the division sign; a 0 and an O look the same).
const letters = "0123456789:$ ?LP+WERTUIOQSDFGHJKAZXCVBM.-x%=YN/"

// Read is the text screen that a shot shows, as far as it is one: what is
// left over, Wrong counts.
func Read(have []uint8) *TextScreen {
	txt := NewText()
	at := func(col, row int) uint8 { // (the picture's column and row)
		spot, line := 2*(col+13), row+PicLine
		if spot < 0 || spot >= shotW || line < 0 || line >= shotH {
			return DimGreen
		}
		return have[line*shotW+spot]
	}
	for row := range txt.Rows {
		for col := range txt.Rows[row] {
			most := 0
			for glyph := 0; glyph < len(letters); glyph++ {
				bits, ink, good, dots := Glyph(uint8(glyph)), uint8(0), true, 0
				for line := 0; line < charLines && good; line++ {
					for dot := 0; dot < 8 && good; dot++ {
						seen := at(WordLeft+8*col+dot, TextPitch*row+line)
						if bits[line/2]>>(7-dot)&1 == 0 {
							good = seen == DimGreen
							continue
						}
						dots++
						good = seen >= 8 && (ink == 0 || seen == ink)
						ink = seen
					}
				}
				if good && dots > most {
					most, txt.Rows[row][col] = dots, Letter{uint8(glyph), ink}
				}
			}
		}
	}
	best, _ := txt.Wrong(have)
	found := *txt
	for row := range txt.Rows {
		for _, right := range []bool{false, true} {
			txt.Pick, txt.Right = row, right
			if off, _ := txt.Wrong(have); off < best {
				best, found = off, *txt
			}
		}
	}
	*txt = found
	return txt
}

// Text is a row's letters.
func (txt *TextScreen) Text(row int) string {
	out := make([]byte, WordCols)
	for col, letter := range txt.Rows[row] {
		out[col] = letters[letter.Glyph]
	}
	return string(out)
}

// Inks is a row's colours, a letter each: r g t b v c w, e the grey.
func (txt *TextScreen) Inks(row int) string {
	out := make([]byte, WordCols)
	for col, letter := range txt.Rows[row] {
		out[col] = "ergtbvcw"[letter.Ink&7]
		if letter.Glyph == GBlank {
			out[col] = ' '
		}
	}
	return string(out)
}
