package vcs

import (
	"fmt"

	"fujigolf/internal/intv"
	"fujigolf/internal/proto"
)

// The words are the FujiNet cartridge's 36-column kernel: fourteen rows of
// 36 letters, a row one ink on one colour behind. Under the picture the
// client shows the kernel's last two rows; every other screen is all
// fourteen.
//
//	HOLE 12  PAR 5  WIND  >12        45   the hole, its par, the wind (an
//	                                      arrow and its speed), the shot clock
//	1W 250Y   PIN 412Y          FAIRWAY   our shot: the club and its carry,
//	                                      the way to the pin, the lie
//	PT 40FT   CUP 18FT        FALL >2.5   ...on the green: the gauge's length,
//	                                      the way to the cup, the green's fall
//	THOM      142Y                ROUGH   another's shot, on the seat's colour
//	1W 250Y   POWER  85%                  the gauge up
//	ON THE FAIRWAY 235Y                   what the last shot did, on the seat's
const (
	WordCols   = 36
	WordRows   = 2
	KernelRow  = 12 // the kernel's row the first row of words is
	KernelRows = 14
	GlyphLines = 12 // scanlines of a row's letters
	RowHeader  = 0
	RowWords   = 1
)

// Words is a row of words: its letters, their ink, the colour behind.
type Words struct {
	Text      [WordCols]byte
	Ink, Back uint8 // NTSC values
}

// ArrowCode is the first of the eight arrows' codes: the client's own
// glyphs, which the kernel takes from code 128 up. An arrow is a column
// pair wide, so it stands on an even column.
const ArrowCode = 0x80

// Arrow is the glyph of the arrow for a direction (0 up, then clockwise by
// eighths of a turn; up is away from the golfer, along the view): twelve
// lines of seven pixels, bit 6 the left one. The Intellivision's arrows,
// seven rows over ten lines.
func Arrow(dir int) [GlyphLines]byte {
	card := intv.Arrow(dir)
	var glyph [GlyphLines]byte
	for line := 0; line < 10; line++ {
		glyph[line] = card[line*7/10] >> 1
	}
	return glyph
}

// TeenCode is the client's glyph for the 1 of a hole's number from 10 to
// 18 on the scorecard, where a hole has two columns and two digits would
// fill them, the numbers running into each other: a thin 1 on its column's
// last pixel, two pixels clear before it. (A glyph is a layer over a
// column pair: the kernel's own digit in the second column shows beside
// it.)
const TeenCode = ArrowCode + 8

// Teen is that glyph: the kernel's digits are ten lines high.
func Teen() [GlyphLines]byte {
	var glyph [GlyphLines]byte
	for line := 0; line < 10; line++ {
		glyph[line] = 0x10
	}
	glyph[1], glyph[2] = 0x30, 0x30
	return glyph
}

// DarkInk is the darkest ink a row of words can have: the kernel takes an
// ink of 0 as "keep the row's own".
const DarkInk = 0x02

// SeatInk is the ink of letters written on a seat's colour.
func SeatInk(seat int) uint8 {
	if Seat[seat%proto.Seats]&0x0E >= 0x08 {
		return DarkInk
	}
	return White
}

func (scr *Screen) clear(row int, ink, back uint8) {
	scr.Words[row] = Words{Ink: ink, Back: back}
	for col := range scr.Words[row].Text {
		scr.Words[row].Text[col] = ' '
	}
}

// Text writes str along a row of words from column col.
func (scr *Screen) Text(row, col int, str string) {
	for idx := 0; idx < len(str) && col+idx < WordCols; idx++ {
		if col+idx >= 0 {
			scr.Words[row].Text[col+idx] = str[idx]
		}
	}
}

// right writes str so that it ends at the row's end.
func (scr *Screen) right(row int, str string) { scr.Text(row, WordCols-len(str), str) }

// arrow writes an arrow and a number after it; col is even.
func (scr *Screen) arrow(row, col, dir int, str string) {
	scr.Words[row].Text[col] = byte(ArrowCode + dir&7)
	scr.Text(row, col+2, str)
}

// Header writes the first row: the hole, its par, the wind (mph 0: calm;
// dir as Arrow's) and the shot clock (negative: none).
func (scr *Screen) Header(hole, par, mph, dir, clock int) {
	scr.clear(RowHeader, White, Black)
	scr.Text(RowHeader, 0, fmt.Sprintf("HOLE %d", hole))
	scr.Text(RowHeader, 9, fmt.Sprintf("PAR %d", par))
	scr.Text(RowHeader, 16, "WIND")
	if mph > 0 {
		scr.arrow(RowHeader, 22, dir, fmt.Sprintf("%d", mph))
	} else {
		scr.Text(RowHeader, 22, "CALM")
	}
	if clock >= 0 {
		scr.right(RowHeader, fmt.Sprintf("%d", clock))
	}
}

// ClubText is the club in hand and how far it goes, as the second row
// begins: "1W 250Y"; the putter (putter true) with the gauge's length in
// feet, "PT 40FT", or alone when no length is known.
func ClubText(name string, carry int, putter bool) string {
	if !putter {
		return fmt.Sprintf("%s %dY", name, carry)
	}
	if carry <= 0 {
		return name
	}
	return fmt.Sprintf("%s %dFT", name, carry)
}

func unit(feet bool) string {
	if feet {
		return "FT"
	}
	return "Y"
}

// Blank empties the second row: white on black.
func (scr *Screen) Blank() { scr.clear(RowWords, White, Black) }

// WordsMine writes the second row for our own shot: the club (ClubText),
// how far the pin is (feet on the green), the lie.
func (scr *Screen) WordsMine(club string, dist int, feet bool, lieName string) {
	scr.clear(RowWords, White, Black)
	scr.Text(RowWords, 0, club)
	scr.Text(RowWords, 10, fmt.Sprintf("PIN %d%s", dist, unit(feet)))
	scr.right(RowWords, lieName)
}

// WordsPutt writes it for a putt of ours: the putter and the feet a full
// gauge rolls the ball (ClubText), the feet to the cup, and the green's
// fall (tenths of a per cent; 0: none).
func (scr *Screen) WordsPutt(club string, dist int, feet bool, fallDir, fall int) {
	scr.clear(RowWords, White, Black)
	scr.Text(RowWords, 0, club)
	scr.Text(RowWords, 10, fmt.Sprintf("CUP %d%s", dist, unit(feet)))
	if fall > 0 {
		scr.Text(RowWords, 25, "FALL")
		scr.arrow(RowWords, 30, fallDir, fmt.Sprintf("%d.%d", fall/10, fall%10))
	}
}

// WordsPower writes it while the gauge is up: the club, and the power
// taken or rising.
func (scr *Screen) WordsPower(club string, power int) {
	scr.clear(RowWords, White, Black)
	scr.Text(RowWords, 0, club)
	scr.Text(RowWords, 10, fmt.Sprintf("POWER %3d%%", power))
}

// WordsOther writes it for a seat's shot we watch, on the seat's colour:
// the name, how far the pin is (feet on the green), the lie.
func (scr *Screen) WordsOther(seat int, name string, dist int, feet bool, lieName string) {
	scr.clear(RowWords, SeatInk(seat), Seat[seat%proto.Seats])
	scr.Text(RowWords, 1, fmt.Sprintf("%.8s", name))
	scr.Text(RowWords, 10, fmt.Sprintf("PIN %d%s", dist, unit(feet)))
	scr.right(RowWords, lieName+" ")
}

// WordsMessage writes what the last shot did, in the row's middle, on the
// colour of the seat whose shot it was; yards 0: none to tell.
func (scr *Screen) WordsMessage(seat int, text string, yards int) {
	if yards > 0 {
		text = fmt.Sprintf("%s %dY", text, yards)
	}
	scr.clear(RowWords, SeatInk(seat), Seat[seat%proto.Seats])
	scr.Text(RowWords, max(0, (WordCols-len(text))/2), text)
}

// Talk writes the server's commentary: yellow on black, from column 0.
func (scr *Screen) Talk(line string) {
	scr.clear(RowWords, 0x1E, Black)
	scr.Text(RowWords, 0, line)
}

// WordsMap writes it under the map.
func (scr *Screen) WordsMap() {
	scr.clear(RowWords, White, Black)
	scr.Text(RowWords, 8, "THE HOLE FROM ABOVE")
}
