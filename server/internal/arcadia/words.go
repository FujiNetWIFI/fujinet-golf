package arcadia

import "fmt"

// The words: two rows of 15 letters under the picture, black on cyan. The
// first cell of a row turns it to characters and shows the green ground.
//
//	12 PAR5 ^12MPH   the hole, its par, the wind (its arrow and speed)...
//	12 PAR5 ^12  45  ...and the shot clock, when there is one
//	1W 250 412Y TEE  our shot: the club and its carry, the way to the pin,
//	                 the lie
//	PT 40F 18F ^2.5  on the green: the gauge's feet, the way to the cup, the
//	                 fall
//	THOMAS 142Y FWY  another's shot
//	1W POWER 85%     the gauge up
//	ON THE FAIRWAY   what the last shot did, and how far on the row over it
const (
	WordCols = 15
	HeadRow  = PicRows
	WordRow  = PicRows + 1
)

// The client's own characters.
const (
	WindGlyph = 0x3C
	FallGlyph = 0x3D
	PerCent   = 0x3E
	Dash      = 0x3F
)

// OwnArt is them at the start: the arrows are put in as they are wanted.
var OwnArt = [4][8]uint8{
	{}, {},
	{0x00, 0x32, 0x32, 0x04, 0x08, 0x10, 0x26, 0x26},
	{0x00, 0x00, 0x00, 0x00, 0x3E, 0x00, 0x00, 0x00},
}

var arrows = [3][8]uint8{
	{0x00, 0x08, 0x1C, 0x3E, 0x7F, 0x08, 0x08, 0x08}, // up
	{0x00, 0x3E, 0x1E, 0x0E, 0x1E, 0x32, 0x60, 0x40}, // up and to the right
	{0x00, 0x08, 0x0C, 0x7E, 0x7F, 0x7E, 0x0C, 0x08}, // right
}

// Arrow is the arrow for a direction: 0 up (along the view), then clockwise
// by eighths of a turn.
func Arrow(dir int) (art [8]uint8) {
	dir &= 7
	from, over, back := dir, false, false
	switch dir {
	case 3:
		from, over = 1, true
	case 4:
		from, over = 0, true
	case 5:
		from, over, back = 1, true, true
	case 6:
		from, back = 2, true
	case 7:
		from, back = 1, true
	}
	for row := 1; row < 8; row++ {
		line := arrows[from][row]
		if over {
			line = arrows[from][8-row]
		}
		if back { // about the seven dots' middle
			turned := uint8(0)
			for bit := 0; bit < 7; bit++ {
				turned |= line >> bit & 1 << (6 - bit)
			}
			line = turned
		}
		art[row] = line
	}
	return art
}

// Glyph is a letter's character.
func Glyph(letter byte) uint8 {
	switch {
	case letter >= '0' && letter <= '9':
		return 0x10 + letter - '0'
	case letter >= 'A' && letter <= 'Z':
		return 0x1A + letter - 'A'
	case letter >= 'a' && letter <= 'z':
		return 0x1A + letter - 'a'
	}
	switch letter {
	case '.':
		return 0x34
	case ',':
		return 0x35
	case '+':
		return 0x36
	case '$':
		return 0x37
	case '%':
		return PerCent
	case '-':
		return Dash
	case '^':
		return WindGlyph
	case '&':
		return FallGlyph
	case '/':
		return 0x01
	}
	return 0
}

// Text writes a row of words from its first letter: the whole row.
func (scr *Screen) Text(row int, str string) {
	scr.Cells[row*Cols] = ToText
	for col := 0; col < WordCols; col++ {
		letter := byte(' ')
		if col < len(str) {
			letter = str[col]
		}
		scr.Cells[row*Cols+1+col] = OnCyan | Glyph(letter)
	}
}

// spread puts one text at the row's start and the other at its end.
func spread(left, right string) string {
	return fmt.Sprintf("%-*.*s%s", WordCols-len(right), WordCols-len(right), left, right)
}

// Header writes the first row: the hole, its par, the wind (mph 0: calm)
// and the shot clock (negative: none).
func (scr *Screen) Header(hole, par, mph, dir, clock int) {
	wind := "CALM"
	if mph > 0 {
		scr.Own[WindGlyph-0x3C] = Arrow(dir)
		wind = fmt.Sprintf("^%d", mph)
		if clock < 0 {
			wind += "MPH"
		}
	}
	left := fmt.Sprintf("%-2d PAR%d %s", hole, par, wind)
	if clock >= 0 {
		left = spread(left, fmt.Sprintf("%2d", clock))
	}
	scr.Text(HeadRow, left)
}

// Lies is the lies' names here, as the CATALOG orders them.
var Lies = [5]string{"TEE", "FWY", "RGH", "SND", "GRN"}

func (scr *Screen) WordsShot(club string, carry, dist, lie int) {
	scr.Text(WordRow, spread(fmt.Sprintf("%s %d %dY", club, carry, dist), Lies[lie]))
}

// WordsPutt is for our own putt: tenths of a per cent of fall.
func (scr *Screen) WordsPutt(club string, gauge, feet, fallDir, fall int) {
	str := fmt.Sprintf("%s %dF %dF", club, gauge, feet)
	if fall > 0 {
		scr.Own[FallGlyph-0x3C] = Arrow(fallDir)
		str = spread(str, fmt.Sprintf("&%d.%d", fall/10, fall%10))
	}
	scr.Text(WordRow, str)
}

func (scr *Screen) WordsPower(club string, power int) {
	scr.Text(WordRow, fmt.Sprintf("%s POWER %3d%%", club, power))
}

func (scr *Screen) WordsOther(name string, dist int, feet bool, lie int) {
	unit := "Y"
	if feet {
		unit = "F"
	}
	scr.Text(WordRow, spread(fmt.Sprintf("%-6.6s %d%s", name, dist, unit), Lies[lie]))
}

func (scr *Screen) WordsMessage(name, text string, yards int) {
	if yards > 0 {
		name = spread(fmt.Sprintf("%.8s", name), fmt.Sprintf("%dY", yards))
	}
	scr.Text(HeadRow, name)
	scr.Text(WordRow, text)
}

func (scr *Screen) WordsMap() { scr.Text(WordRow, "FROM ABOVE") }
