package a78

// What stands and moves on the picture. Places are the picture's pixels, as
// the server's scene and script have them.

func (scr *Screen) add(col, row int, art [][]uint8) {
	scr.Objects = append(scr.Objects, Object{X: col, Y: row, Art: art})
}

func picture(rows ...string) (art [][]uint8) {
	inks := map[rune]uint8{'.': Clear, '#': White, 'o': Black, '*': Red}
	for _, text := range rows {
		var line []uint8
		for _, mark := range text {
			line = append(line, inks[mark])
		}
		art = append(art, line)
	}
	return
}

// balls is the ball at its three sizes, dark around it so that it shows on
// sand. A pixel is nearly two lines wide.
var balls = [3][][]uint8{
	picture(".o..", "o#o.", "o#o.", ".o.."),
	picture(".oo.", "o##o", "o##o", "o##o", ".oo."),
	picture(".oo.", "o##o", "o##o", "o##o", "o##o", ".oo."),
}

// shades is the ball's shadow, by the ball's size.
var shades = [3][][]uint8{picture("oo"), picture("oo"), picture("ooo.")}

// Ball is the ball, its left at col and its foot on row; Shadow is a dark
// bar where it would land.
func (scr *Screen) Ball(col, row, size int) {
	if size > 0 && row < PicH {
		art := balls[min(size, 3)-1]
		scr.add(col-1, row-len(art)+2, art)
	}
}

func (scr *Screen) Shadow(col, row, size int) {
	if size > 0 && row < PicH {
		scr.add(col, row, shades[min(size, 3)-1])
	}
}

// Pin is the pole, dark at its right, and its flag, from its foot up.
func (scr *Screen) Pin(col, row, high int) {
	if high <= 0 || row >= PicH {
		return
	}
	high = max(high, 2)
	flag := min(6, max(2, high/3))
	var art [][]uint8
	for down := 0; down < high; down++ {
		line := []uint8{White, Black}
		if down < flag {
			long := max(2, flag-down/2)
			for spot := 0; spot < long; spot++ {
				if spot+1 < len(line) {
					line[spot+1] = Red
				} else {
					line = append(line, Red)
				}
			}
		}
		art = append(art, line)
	}
	scr.add(col, row-high+1, art)
	scr.Objects[len(scr.Objects)-1].Pin = true
}

var aimArt = picture(
	".ooo..",
	".o#o..",
	".o#o..",
	"oo#oo.",
	"o###o.",
	".o#o..",
	"..o...",
)

// Aim is the aim mark: an arrow that stands on its row.
func (scr *Screen) Aim(quarter, row int) {
	if row < PicH {
		scr.add(quarter/4-2, row-6, aimArt)
	}
}

// The swing gauge, up the picture's left, on whole zones: red over 100%,
// green to the line, blue under it. Its height is the square root of the
// power: a tick every 10%.
const (
	GaugeCol  = 7
	GaugeW    = 6
	GaugeFull = 88  // rows from the line to 100%
	GaugeMax  = 96  // ...to the top
	GaugeLow  = 31  // rows under the line
	GaugeZero = 112 // the line's row
)

var ticks = map[int]bool{28: true, 39: true, 48: true, 56: true, 68: true, 74: true, 79: true, 83: true}

// GaugeRow is the row `rise` rows above the line, filled `level` rows. What
// is filled is bright; what is not is dark, hatched over 100% to show how
// far there is to go too far.
func GaugeRow(rise, level int) []uint8 {
	full, edge := uint8(Lime), uint8(White)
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
	switch {
	case rise == 0 || rise == 62 || rise == 63 || rise == GaugeFull || rise == GaugeMax || rise == -GaugeLow:
		return []uint8{edge, edge, edge, edge, edge, edge}
	case ticks[rise]:
		return []uint8{edge, edge, fill, fill, edge, edge}
	case rise > GaugeFull && fill == Black && rise&1 == 0:
		return []uint8{edge, full, fill, full, fill, edge}
	}
	return []uint8{edge, fill, fill, fill, fill, edge}
}

var markArt = picture(
	"..oo..",
	".o#o..",
	"o##ooo",
	"#####o",
	"o##ooo",
	".o#o..",
	"..oo..",
)

// Swing is the gauge filled `level` rows, and the falling mark beside it at
// `mark` rows over the line.
func (scr *Screen) Swing(level, mark int, falling bool) {
	var art [][]uint8
	for rise := GaugeMax; rise >= -GaugeLow; rise-- {
		art = append(art, GaugeRow(rise, level))
	}
	scr.add(GaugeCol, GaugeZero-GaugeMax, art)
	if falling {
		scr.add(GaugeCol+GaugeW, GaugeZero-mark-3, markArt)
	}
}
