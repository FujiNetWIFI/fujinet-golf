package sms

// What stands and moves on the picture. Places are the picture's pixels, as
// the server's scene and script have them.

// add puts a sprite there. The chip has no places left of the screen: one
// that is part way off that side stands at the edge.
func (scr *Screen) add(col, row int, art [Tile][Tile]uint8) {
	if col > -Tile && col < 0 {
		col = 0
	}
	if col < 0 || col >= Wide || PicY+row < 1 {
		return
	}
	scr.Sprites = append(scr.Sprites, Sprite{X: col, Y: PicY + row, Art: art})
}

// BallW is the ball's width and height at a size of 1 to 3.
func BallW(size int) int { return size + 1 }

// Ball is the ball, its left at col and its foot on row, dark around it so
// that it shows on sand; Shadow is a dark bar where it would land.
func (scr *Screen) Ball(col, row, size int) {
	if size <= 0 || row >= PicH {
		return
	}
	scr.add(col-1, row-BallW(size), ballArt(size))
}

func ballArt(size int) (art [Tile][Tile]uint8) {
	wide := BallW(size)
	for line := 0; line < wide+2; line++ {
		for spot := 0; spot < wide+2; spot++ {
			inside := line > 0 && line <= wide && spot > 0 && spot <= wide
			corner := (line == 0 || line == wide+1) && (spot == 0 || spot == wide+1)
			if inside {
				art[line][spot] = White
			} else if !corner {
				art[line][spot] = Black
			}
		}
	}
	return
}

func (scr *Screen) Shadow(col, row, size int) {
	if size > 0 && row < PicH {
		scr.add(col, row, shadeArt(size))
	}
}

func shadeArt(size int) (art [Tile][Tile]uint8) {
	for spot := 0; spot < BallW(size)+1; spot++ {
		art[0][spot] = Black
	}
	return
}

// FlagSize is the flag's rows; its top one is as many pixels long, and half
// as many more.
func FlagSize(high int) int { return min(5, max(2, high/3)) }

// Pin is the pole, dark at its right, and its flag, in one column of
// sprites from its foot up.
func (scr *Screen) Pin(col, row, high int) {
	for idx, art := range pinArt(min(high, PinMax)) {
		scr.add(col, row-Tile+1-idx*Tile, art)
	}
}

// PinMax is the longest pin there is art for.
const PinMax = 96

// pinArt is a pin's sprites from its foot up.
func pinArt(high int) (parts [][Tile][Tile]uint8) {
	flag := FlagSize(high)
	for foot := 0; foot < high; foot += Tile {
		var art [Tile][Tile]uint8
		for line := range art {
			rise := foot + Tile - 1 - line // rows above the foot
			if rise >= high {
				continue
			}
			art[line][0], art[line][1] = White, Black
			if down := high - 1 - rise; down < flag {
				for spot := 1; spot <= flag*3/2-down/2; spot++ {
					art[line][spot] = Red
				}
			}
		}
		parts = append(parts, art)
	}
	return
}

// Aim is the aim mark: an arrow that stands on its row.
func (scr *Screen) Aim(quarter, row int) {
	if row < PicH {
		scr.add(quarter/4-3, row-7, aimArt)
	}
}

var aimArt = picture(
	"..ooo...",
	"..o#o...",
	"..o#o...",
	"ooo#ooo.",
	"o#####o.",
	".o###o..",
	"..o#o...",
	"...o....",
)

func picture(rows ...string) (art [Tile][Tile]uint8) {
	for line, text := range rows {
		for col, mark := range text {
			switch mark {
			case '#':
				art[line][col] = White
			case 'o':
				art[line][col] = Black
			case '*':
				art[line][col] = Red
			}
		}
	}
	return
}

// The swing gauge: one column of sprites up the picture's left. Its zones
// end where sprites do: red over 100%, green to the line, blue under it.
// Its height is the square root of the power: a tick every 10%.
const (
	GaugeCol  = 12
	GaugeFull = 88  // rows from the line to 100%
	GaugeMax  = 96  // ...to the top
	GaugeLow  = 31  // rows under the line
	GaugeZero = 104 // the line's row
)

var ticks = map[int]bool{28: true, 39: true, 48: true, 56: true, 68: true, 74: true, 79: true, 83: true}

// GaugeRow is the row `up` rows above the line, filled `level` rows. What
// is filled is bright; what is not is dark, hatched over 100% to show how
// far there is to go too far.
func GaugeRow(rise, level int) [Tile]uint8 {
	full, edge := uint8(Green), uint8(White)
	switch {
	case rise > GaugeFull:
		full = Red
	case rise <= 0:
		full = Blue
	}
	fill := uint8(Black)
	if rise <= 0 || rise <= level {
		fill = full
	}
	row := [Tile]uint8{edge, fill, fill, fill, fill, fill, fill, edge}
	switch {
	case rise == 0 || rise == 62 || rise == 63 || rise == GaugeFull || rise == GaugeMax || rise == -GaugeLow:
		row = [Tile]uint8{edge, edge, edge, edge, edge, edge, edge, edge}
	case ticks[rise]:
		row = [Tile]uint8{edge, edge, edge, fill, fill, edge, edge, edge}
	case rise > GaugeFull && fill == Black && rise&1 == 0:
		row = [Tile]uint8{edge, full, fill, full, fill, full, fill, edge}
	}
	return row
}

// Swing is the gauge filled `level` rows, and the falling mark beside it at
// `mark` rows over the line.
func (scr *Screen) Swing(level, mark int, falling bool) {
	if falling {
		scr.add(GaugeCol+Tile, GaugeZero-mark-3, markArt)
	}
	for top := GaugeZero - GaugeMax; top <= GaugeZero+GaugeLow; top += Tile {
		scr.add(GaugeCol, top, gaugeArt(GaugeZero-top, level))
	}
}

// gaugeArt is the gauge's sprite whose first row is `up` rows over the line.
func gaugeArt(rise, level int) (art [Tile][Tile]uint8) {
	for line := range art {
		art[line] = GaugeRow(rise-line, level)
	}
	return
}

var markArt = picture(
	"...oo...",
	"..o#o...",
	".o##oooo",
	"o######o",
	".o##oooo",
	"..o#o...",
	"...oo...",
)
