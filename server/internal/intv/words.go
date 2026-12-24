package intv

import "fmt"

// The words: a header row over the picture and one row under it, twenty
// letters each, white on black with the numbers a golfer reads in yellow.
//
//	HOLE 12 PAR 5 >12 45     the hole, its par, the wind (an arrow and its
//	                         speed), the shot clock while it runs
//	1W 250Y 412Y FAIRWAY     our shot: the club and its carry, the way to
//	                         the pin, the lie on the lie's own colour
//	PT 40FT 18FT >2.5        ...on the green: the gauge's length, the way
//	                         to the cup, the green's fall
//	THOM    142Y ROUGH       another's shot: the name on the seat's colour
//	1W 250Y POWER  85%       the gauge up
//	ON THE FAIRWAY 235Y      what the last shot did

// the arrows, pointing up and up and to the right; the other six are
// these turned
var arrowUp = [8]string{
	"...#....",
	"..###...",
	".#####..",
	"#######.",
	"..###...",
	"..###...",
	"..###...",
	"........",
}

var arrowUpRight = [8]string{
	".######.",
	"...####.",
	"..#####.",
	".###.##.",
	"###...#.",
	".#......",
	"........",
	"........",
}

// Arrow is the arrow for a direction: 0 up, then clockwise by eighths of a
// turn. Up is away from the golfer, along the view.
func Arrow(dir int) [8]byte {
	art := arrowUp
	if dir&1 != 0 {
		art = arrowUpRight
	}
	var grid [8][8]bool
	for row, text := range art {
		for col, mark := range text {
			grid[row][col] = mark == '#'
		}
	}
	// a quarter turn clockwise moves (row, col) of a 7 by 7 drawing to (col, 6-row)
	for turn := 0; turn < dir>>1&3; turn++ {
		var next [8][8]bool
		for row := 0; row < 7; row++ {
			for col := 0; col < 7; col++ {
				next[col][6-row] = grid[row][col]
			}
		}
		grid = next
	}
	var card [8]byte
	for row := range grid {
		for col, lit := range grid[row] {
			if lit {
				card[row] |= 0x80 >> col
			}
		}
	}
	return card
}

// LieColour is the colour a lie's name is written on, and the letters'.
func LieColour(lie int) (front, back uint8) {
	switch lie {
	case 1: // fairway
		return White, Green
	case 2: // rough
		return White, Brown
	case 3: // sand
		return Black, Tan
	case 4: // green
		return Black, YellowGreen
	}
	return Black, White // the tee
}

// SeatLetters is the colour of letters written on a seat's colour.
func SeatLetters(seat int) uint8 {
	switch Seat[seat] {
	case Red, Blue, Purple:
		return White
	}
	return Black
}

func (scr *Screen) clearRow(row int) {
	for col := 0; col < Cols; col++ {
		scr.Backtab[row*Cols+col] = Word(0, false, White, Black)
	}
}

// Header writes the header row: the hole, its par, the wind (mph 0: calm;
// dir as Arrow's) and the shot clock (negative: none).
func (scr *Screen) Header(hole, par, mph, dir, clock int) {
	scr.clearRow(0)
	scr.Text(0, 0, White, Black, "HOLE")
	scr.Text(0, 5, Yellow, Black, fmt.Sprintf("%d", hole))
	scr.Text(0, 8, White, Black, "PAR")
	scr.Text(0, 12, Yellow, Black, fmt.Sprintf("%d", par))
	if mph > 0 {
		scr.Gram[GramWind] = Arrow(dir)
		scr.Card(0, 14, GramWind, Yellow, Black)
		scr.Text(0, 15, Yellow, Black, fmt.Sprintf("%d", mph))
	} else {
		scr.Text(0, 14, White, Black, "CALM")
	}
	if clock >= 0 {
		scr.Text(0, 18, White, Black, fmt.Sprintf("%2d", clock))
	}
}

// the lie's name at the row's end, on the lie's colour
func (scr *Screen) lie(lie int, name string) {
	if len(name) > 7 {
		name = name[:7]
	}
	front, back := LieColour(lie)
	scr.Text(WordsRow, Cols-len(name), front, back, name)
}

// club and carry at the row's start: "1W 250Y", or the putter and the
// gauge's length in feet
func (scr *Screen) club(name string, carry int, feet bool) {
	scr.clearRow(WordsRow)
	scr.Text(WordsRow, 0, White, Black, name)
	unit := "Y"
	if feet {
		unit = "FT"
	}
	scr.Text(WordsRow, 3, White, Black, fmt.Sprintf("%d%s", carry, unit))
}

// WordsMine writes the row of words for our own shot: the club, how far
// it carries, how far the pin is, the lie.
func (scr *Screen) WordsMine(club string, carry, dist, lie int, lieName string) {
	scr.club(club, carry, false)
	scr.Text(WordsRow, 8, Yellow, Black, fmt.Sprintf("%dY", dist))
	scr.lie(lie, lieName)
}

// WordsPutt writes it for a putt of ours: the putter, the feet a full
// gauge rolls the ball, the feet to the cup, and the green's fall (tenths
// of a per cent; 0: none).
func (scr *Screen) WordsPutt(club string, gauge, feet, fallDir, fall int) {
	scr.club(club, gauge, true)
	scr.Text(WordsRow, 8, Yellow, Black, fmt.Sprintf("%dFT", feet))
	if fall > 0 {
		scr.Gram[GramFall] = Arrow(fallDir)
		scr.Card(WordsRow, 13, GramFall, Yellow, Black)
		scr.Text(WordsRow, 14, Yellow, Black, fmt.Sprintf("%d.%d", fall/10, fall%10))
	}
}

// WordsPower writes it while the gauge is up: the club, and the power
// taken or rising.
func (scr *Screen) WordsPower(club string, carry, power int) {
	scr.club(club, carry, false)
	scr.Text(WordsRow, 8, White, Black, "POWER")
	scr.Text(WordsRow, 15, Yellow, Black, fmt.Sprintf("%3d%%", power))
}

// WordsOther writes it for another seat's shot: the name on the seat's
// colour, how far the pin is (feet on the green), the lie.
func (scr *Screen) WordsOther(seat int, name string, dist int, feet bool, lie int, lieName string) {
	scr.clearRow(WordsRow)
	scr.Text(WordsRow, 0, SeatLetters(seat), Seat[seat], fmt.Sprintf("%-8.8s", name))
	unit := "Y"
	if feet {
		unit = "FT"
	}
	scr.Text(WordsRow, 8, Yellow, Black, fmt.Sprintf("%d%s", dist, unit))
	scr.lie(lie, lieName)
}

// WordsMessage writes what the last shot did, in the row's middle, on the
// colour of the seat whose shot it was; yards 0: none to tell.
func (scr *Screen) WordsMessage(seat int, text string, yards int) {
	if yards > 0 {
		text = fmt.Sprintf("%s %dY", text, yards)
	}
	for col := 0; col < Cols; col++ {
		scr.Backtab[WordsRow*Cols+col] = Word(0, false, SeatLetters(seat), Seat[seat])
	}
	scr.Text(WordsRow, max(0, (Cols-len(text))/2), SeatLetters(seat), Seat[seat], text)
}
