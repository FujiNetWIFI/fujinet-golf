package astro

import (
	"fmt"

	"fujigolf/internal/proto"
)

// The words: a header row over the picture and one row under it, forty
// letters each, white on black with the numbers a golfer reads in yellow.
//
//	HOLE 12  PAR 5  412 YDS      WIND >12   45    the hole, its par and length, the wind (an
//	                                              arrow and its speed), the shot clock
//	1W 250Y   412Y TO THE PIN         FAIRWAY     our shot: the club and its carry, the way to
//	                                              the pin, the lie in the lie's own colour
//	PT 40FT   18FT TO THE CUP      FALLS >2.5     ...on the green: the gauge's length, the way
//	                                              to the cup, the green's fall
//	THOM      142Y TO THE PIN           ROUGH     another's shot: the name in the seat's colour
//	1W 250Y   POWER  85%                          the gauge up
//	         ON THE FAIRWAY 235Y                  what the last shot did, in the seat's colour
const (
	headLine  = HeadLine
	wordsLine = WordsLine
	Arrow     = 0x80 // the first of the eight arrows' codes
)

// LieColour is the colour a lie's name is written in.
func (lk *Look) LieColour(lie int) uint8 {
	switch lie {
	case 1: // fairway
		return lk.Ramp[proto.CFairway][0]
	case 2: // rough
		return lk.Ramp[proto.CRough][0]
	case 3: // sand
		return lk.Ramp[proto.CSand][Steps-1]
	case 4: // green
		return lk.Ramp[proto.CGreen][0]
	}
	return White // the tee
}

func (scr *Screen) clear(line int) {
	for row := 0; row < 5; row++ {
		for col := 0; col < PicW; col++ {
			scr.Plot(col, line+row, 0)
		}
	}
}

// Header writes the header row: the hole, its par and yards, the wind (mph
// 0: calm; dir as Arrows) and the shot clock (negative: none).
func (scr *Screen) Header(hole, par, yards, mph, dir, clock int) {
	scr.clear(headLine)
	scr.Text(headLine, 0, TextWhite, 0, "HOLE")
	scr.Text(headLine, 5, TextYellow, 0, fmt.Sprintf("%d", hole))
	scr.Text(headLine, 9, TextWhite, 0, "PAR")
	scr.Text(headLine, 13, TextYellow, 0, fmt.Sprintf("%d", par))
	scr.Text(headLine, 16, TextYellow, 0, fmt.Sprintf("%d", yards))
	scr.Text(headLine, 20, TextWhite, 0, "YDS")
	if mph > 0 {
		scr.Text(headLine, 27, TextWhite, 0, "WIND")
		scr.Text(headLine, 32, TextAccent, 0, string(rune(Arrow+dir&7)))
		scr.Text(headLine, 33, TextYellow, 0, fmt.Sprintf("%d", mph))
	} else {
		scr.Text(headLine, 27, TextWhite, 0, "CALM")
	}
	if clock >= 0 {
		scr.Text(headLine, 38, TextWhite, 0, fmt.Sprintf("%2d", clock))
	}
}

// the lie's name at the row's end, in the lie's colour (the right half's
// accent)
func (scr *Screen) lie(lie int, name string) {
	scr.WordsColours(scr.Look.Seat[scr.Seat&(proto.Seats-1)], scr.Look.LieColour(lie))
	scr.Text(wordsLine, Cols-len(name), TextAccent, 0, name)
}

// club and carry at the row's start: "1W 250Y", or the putter and the
// gauge's length in feet
func (scr *Screen) club(name string, carry int, feet bool) {
	scr.clear(wordsLine)
	scr.Text(wordsLine, 0, TextWhite, 0, name)
	unit := "Y"
	if feet {
		unit = "FT"
	}
	scr.Text(wordsLine, 3, TextWhite, 0, fmt.Sprintf("%d%s", carry, unit))
}

func (scr *Screen) way(dist int, feet bool) {
	unit, to := "Y", "TO THE PIN"
	if feet {
		unit, to = "FT", "TO THE CUP"
	}
	num := fmt.Sprintf("%d%s", dist, unit)
	scr.Text(wordsLine, 10, TextYellow, 0, num)
	scr.Text(wordsLine, 11+len(num), TextWhite, 0, to)
}

// WordsMine writes the row of words for our own shot: the club, how far
// it carries, how far the pin is, the lie.
func (scr *Screen) WordsMine(club string, carry, dist, lie int, lieName string) {
	scr.club(club, carry, false)
	scr.way(dist, false)
	scr.lie(lie, lieName)
}

// WordsPutt writes it for a putt of ours: the putter, the feet a full
// gauge rolls the ball, the feet to the cup, and the green's fall (tenths
// of a per cent; 0: none).
func (scr *Screen) WordsPutt(club string, gauge, feet, fallDir, fall int) {
	scr.club(club, gauge, true)
	scr.way(feet, true)
	if fall > 0 {
		scr.Text(wordsLine, 29, TextWhite, 0, "FALLS")
		scr.Text(wordsLine, 35, TextYellow, 0, string(rune(Arrow+fallDir&7)))
		scr.Text(wordsLine, 36, TextYellow, 0, fmt.Sprintf("%d.%d", fall/10, fall%10))
	}
}

// WordsPower writes it while the gauge is up: the club, and the power
// taken or rising.
func (scr *Screen) WordsPower(club string, carry, power int) {
	scr.club(club, carry, false)
	scr.Text(wordsLine, 10, TextWhite, 0, "POWER")
	scr.Text(wordsLine, 16, TextYellow, 0, fmt.Sprintf("%3d%%", power))
}

// WordsOther writes it for another seat's shot: the name in the seat's
// colour, how far the pin is (feet on the green), the lie.
func (scr *Screen) WordsOther(name string, dist int, feet bool, lie int, lieName string) {
	scr.clear(wordsLine)
	scr.way(dist, feet)
	scr.lie(lie, lieName)
	scr.Text(wordsLine, 0, TextAccent, 0, fmt.Sprintf("%-8.8s", name))
}

// WordsMessage writes what the last shot did, in the row's middle, in the
// colour of the seat whose shot it was; yards 0: none to tell.
func (scr *Screen) WordsMessage(text string, yards int) {
	seat := scr.Look.Seat[scr.Seat&(proto.Seats-1)]
	scr.WordsColours(seat, seat)
	scr.clear(wordsLine)
	col := max(0, (Cols-len(text))/2)
	if yards > 0 {
		num := fmt.Sprintf("%dY", yards)
		col = max(0, (Cols-len(text)-1-len(num))/2)
		scr.Text(wordsLine, col+len(text)+1, TextYellow, 0, num)
	}
	scr.Text(wordsLine, col, TextAccent, 0, text)
}
