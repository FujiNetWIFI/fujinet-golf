package chf

import "fmt"

// The words: two rows under the picture, 24 letters each, four pixels by
// six a letter. The first row is white on black. The second is too when the
// shot is ours; another seat's shot, and what a shot did, are on light grey
// in the colour of the seat whose it is.
//
//	HOLE 12 PAR 5 >>12MPH 45   the hole, its par, the wind (an arrow two
//	                           letters wide, and its speed), the shot clock
//	1W 250Y  412Y    FAIRWAY   our shot: the club and its carry, the way to
//	                           the pin, the lie
//	PT 40FT  18FT  FALL>>2.5   ...on the green: the gauge's length, the way
//	                           to the cup, the green's fall
//	THOM     142Y      ROUGH   another's shot
//	1W 250Y  POWER  85%        the gauge up
//	  ON THE FAIRWAY 235Y      what the last shot did
//
// Every other screen is nine rows of these letters.
const (
	CellW    = 4
	CellH    = 6
	Cols     = 24
	TextLeft = 7 // the first letter's column in the video memory
	HeadTop  = PicTop + PicH
	WordsTop = HeadTop + CellH
)

// the arrows, pointing up, up and to the right, and right; the other five
// are these turned over
var arrowArt = [3][5]string{
	{
		"...#...",
		"..###..",
		".#####.",
		"...#...",
		"...#...",
	},
	{
		"..#####",
		"....###",
		"...##.#",
		".##....",
		"#......",
	},
	{
		"...#...",
		"...###.",
		"#######",
		"...###.",
		"...#...",
	},
}

// Arrow is the arrow for a direction (0 up, then clockwise by eighths of a
// turn; up is away from the golfer, along the view): five rows of seven
// pixels, bit 7 leftmost.
func Arrow(dir int) [5]uint8 {
	dir &= 7
	art, over, back := dir, false, false // turned upside down, turned left for right
	switch dir {
	case 3:
		art, over = 1, true
	case 4:
		art, over = 0, true
	case 5:
		art, over, back = 1, true, true
	case 6:
		art, back = 2, true
	case 7:
		art, back = 1, true
	}
	var out [5]uint8
	for row := range out {
		text := arrowArt[art][row]
		if over {
			text = arrowArt[art][4-row]
		}
		for col, mark := range text {
			if mark == '#' {
				at := col
				if back {
					at = 6 - col
				}
				out[row] |= 0x80 >> at
			}
		}
	}
	return out
}

// Band clears a row of words whose first line is `top`, in a palette.
func (scr *Screen) Band(top int, pal uint8) {
	for row := top; row < top+CellH; row++ {
		scr.Pal[row] = pal
		for col := 0; col < Wide-3; col++ {
			scr.Plot(col, row, 0)
		}
	}
}

// Text writes str from column col of the row of words at `top`: a letter's
// cell has its blank line above it.
func (scr *Screen) Text(top, col int, ink uint8, str string) {
	for idx := 0; idx < len(str) && col+idx < Cols; idx++ {
		code := int(str[idx]) - 0x20
		if code < 0 || code >= len(Font) {
			code = 0
		}
		for row, bits := range Font[code] {
			for across := 0; across < 3; across++ {
				if bits>>(2-across)&1 != 0 {
					scr.Plot(TextLeft+(col+idx)*CellW+across, top+1+row, ink)
				}
			}
		}
	}
}

// arrow draws an arrow two letters wide at column col.
func (scr *Screen) arrow(top, col, dir int, ink uint8) {
	for row, bits := range Arrow(dir) {
		for across := 0; across < 7; across++ {
			if bits&(0x80>>across) != 0 {
				scr.Plot(TextLeft+col*CellW+across, top+1+row, ink)
			}
		}
	}
}

// Header writes the first row: the hole, its par, the wind (mph 0: calm;
// dir as Arrow's) and the shot clock (negative: none).
func (scr *Screen) Header(hole, par, mph, dir, clock int) {
	scr.Band(HeadTop, PalWords)
	scr.Text(HeadTop, 0, Blue, fmt.Sprintf("HOLE %d", hole))
	scr.Text(HeadTop, 8, Blue, fmt.Sprintf("PAR %d", par))
	if mph > 0 {
		scr.arrow(HeadTop, 14, dir, Blue)
		scr.Text(HeadTop, 16, Blue, fmt.Sprintf("%dMPH", mph))
	} else {
		scr.Text(HeadTop, 14, Blue, "CALM")
	}
	if clock >= 0 {
		scr.Text(HeadTop, 22, Blue, fmt.Sprintf("%2d", clock))
	}
}

// words clears the second row in a palette (and the two lines under it,
// which some televisions show).
func (scr *Screen) words(pal uint8) {
	scr.Band(WordsTop, pal)
	scr.Pal[High-2], scr.Pal[High-1] = pal, pal
}

func unit(feet bool) string {
	if feet {
		return "FT"
	}
	return "Y"
}

// club and carry at the row's start: "1W 250Y", or the putter and the
// gauge's length in feet
func (scr *Screen) club(name string, carry int, feet bool) {
	scr.words(PalWords)
	scr.Text(WordsTop, 0, Blue, name)
	scr.Text(WordsTop, 3, Blue, fmt.Sprintf("%d%s", carry, unit(feet)))
}

func (scr *Screen) right(ink uint8, str string) { scr.Text(WordsTop, Cols-len(str), ink, str) }

// WordsShot writes the second row for our own shot: the club and how far it
// carries (or the feet a full gauge putts), how far the pin is, and the
// lie, or the green's fall if it has one (tenths of a per cent).
func (scr *Screen) WordsShot(club string, carry int, putter bool, dist int, feet bool, lie string, fallDir, fall int) {
	scr.club(club, carry, putter)
	scr.Text(WordsTop, 9, Blue, fmt.Sprintf("%d%s", dist, unit(feet)))
	if fall > 0 && feet {
		scr.Text(WordsTop, 15, Blue, "FALL")
		scr.arrow(WordsTop, 19, fallDir, Blue)
		scr.Text(WordsTop, 21, Blue, fmt.Sprintf("%d.%d", fall/10, fall%10))
		return
	}
	scr.right(Blue, lie)
}

// WordsPower writes it while the gauge is up: the club, and the power taken
// or rising.
func (scr *Screen) WordsPower(club string, carry int, feet bool, power int) {
	scr.club(club, carry, feet)
	scr.Text(WordsTop, 9, Blue, fmt.Sprintf("POWER %3d%%", power))
}

// WordsOther writes it for another seat's shot.
func (scr *Screen) WordsOther(seat int, name string, dist int, feet bool, lie string) {
	ink := SeatInk(seat)
	scr.words(PalGrey)
	scr.Text(WordsTop, 0, ink, fmt.Sprintf("%-8.8s", name))
	scr.Text(WordsTop, 9, ink, fmt.Sprintf("%d%s", dist, unit(feet)))
	scr.right(ink, lie)
}

// WordsMessage writes what the last shot did, in the row's middle; yards 0:
// none to tell.
func (scr *Screen) WordsMessage(seat int, text string, yards int) {
	if yards > 0 {
		text = fmt.Sprintf("%s %dY", text, yards)
	}
	scr.words(PalGrey)
	scr.Text(WordsTop, max(0, (Cols-len(text))/2), SeatInk(seat), text)
}

// WordsNone clears it: nobody's shot.
func (scr *Screen) WordsNone() { scr.words(PalWords) }

// WordsMap writes it over the map.
func (scr *Screen) WordsMap() {
	scr.words(PalWords)
	scr.Text(WordsTop, 2, Blue, "THE HOLE FROM ABOVE")
}
