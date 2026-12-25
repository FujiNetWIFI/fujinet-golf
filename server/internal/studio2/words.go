package studio2

import "fmt"

// The words under the picture are four rows of sixteen of the cartridge's
// small letters, lit on dark, a row every six lines:
//
//	2 P5 512Y  >12    the hole, its par and length; the wind
//	SHOT 1     380Y   the stroke and the way to the pin (another's: the name)
//	1W 250Y     TEE   the club and its carry; the lie
//	5 SWING   7 MAP   the keys, the last message, the green's fall
const (
	WordRows = 4
	WordCols = 16
	wordTop  = PicH + 1
	wordStep = 6
)

// Text writes str on a row of words from column col. An arrow (Arrow) is
// a letter from 80H.
func (scr *Screen) Text(row, col int, str string) {
	for num := 0; num < len(str); num++ {
		for line := 0; line < 5; line++ {
			bits := uint8(0)
			if code := str[num]; code < 128 {
				bits = font[code][line]
			} else {
				bits = Arrows[code&7][line]
			}
			for dot := 0; dot < 3; dot++ {
				scr.Plot((col+num)*4+dot, wordTop+row*wordStep+line, bits>>(2-dot)&1 != 0)
			}
		}
	}
}

func (scr *Screen) right(row int, str string) { scr.Text(row, WordCols-len(str), str) }

// Arrows point away from the golfer, then clockwise by eighths of a turn.
var Arrows = [8][5]uint8{
	{2, 7, 2, 2, 2}, {7, 3, 5, 4, 4}, {0, 2, 7, 2, 0}, {4, 4, 5, 3, 7},
	{2, 2, 2, 7, 2}, {1, 1, 5, 6, 7}, {0, 2, 7, 2, 0}, {7, 6, 5, 1, 1},
}

// Arrow is the letter of the arrow for a direction. Three dots cannot
// point across, so east and west are the font's solid heads.
func Arrow(dir int) string {
	switch dir & 7 {
	case 2:
		return "\x06"
	case 6:
		return "\x07"
	}
	return string([]byte{byte(0x80 + dir&7)})
}

// Header writes the first row.
func (scr *Screen) Header(hole, par, yards, mph, dir int) {
	scr.Text(0, 0, fmt.Sprintf("%d P%d %dY", hole, par, yards))
	if mph > 0 {
		scr.right(0, Arrow(dir)+fmt.Sprintf("%d", mph))
	}
}

// Second writes the row of whose shot it is and the way to the pin.
func (scr *Screen) Second(who string, dist int, feet bool) {
	unit := "Y"
	if feet {
		unit = "FT"
	}
	scr.Text(1, 0, who)
	scr.right(1, fmt.Sprintf("%d%s", dist, unit))
}

// Row writes a row's left and right.
func (scr *Screen) Row(row int, left, right string) {
	scr.Text(row, 0, left)
	scr.right(row, right)
}
