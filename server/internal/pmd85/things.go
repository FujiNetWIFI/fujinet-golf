package pmd85

// What stands and moves on the picture. A thing is an art of lit dots and
// black ones over the picture's; the black round a thing is what it is seen
// by on ground that is all lit. What moves is lit in the cells' own hues: one
// of its own would need the rest of each cell black, and black that changes
// its shape at every step is worse to see than another hue. Only the flag
// has one. It gives it to every cell it has a dot in, whole (both lines of a
// pair, or a ColorACE would make a third colour of the two).

// Keep is no hue: the cells keep theirs.
var Keep = Hue{1, 1}

// Art is rows of marks: '#' lit, 'o' black, anything else not the thing's.
type Art []string

// Stamp puts art on the picture, its left and top at col, row. With alone,
// what else its cells hold goes black: a cell that changed its hue would
// show the picture in the thing's.
func (scr *Screen) Stamp(col, row int, art Art, hue Hue, alone bool) {
	type cell struct{ col, top int }
	seen := map[cell]bool{}
	each := func(do func(x, y int, lit bool)) {
		for down, text := range art {
			for over, mark := range text {
				x, y := col+over, row+down
				if (mark == '#' || mark == 'o') && x >= 0 && x < PicW && y >= 0 && y < PicH {
					do(x, y, mark == '#')
				}
			}
		}
	}
	if hue != Keep {
		each(func(x, y int, lit bool) {
			spot := cell{x / CellW, y &^ 1}
			if !lit || seen[spot] {
				return
			}
			seen[spot] = true
			for line := range hue {
				was := &scr.Byte[PicY+spot.top+line][spot.col]
				*was = *was&Dots | hue[line]
				if alone {
					*was = hue[line]
				}
			}
		})
	}
	each(func(x, y int, lit bool) {
		was, dot := &scr.Byte[PicY+y][x/CellW], byte(1)<<(x%CellW)
		if *was &^= dot; lit {
			*was |= dot
		}
	})
}

// Things is what is on the picture.
type Things struct {
	PinX, PinY, PinH int // its foot, its height in rows (0: none)
	Aim, AimRow      int // the aim mark: quarter pixels (-1: none)
	Pose             int // the golfer's (-1: nobody)
	GolferX, GolferY int // the ball he stands to
	BallX, BallY     int // the ball: its left, its foot's row
	Size             int // 0-3 (0: hidden)
	Shadow           int // the row of its shadow (-1: none)
	Gauge            int // the rows filled (-1: no gauge)
	Mark             int // the falling mark's rows above the line (NoMark: none)
}

// NoMark says the gauge has no falling mark.
const NoMark = -128

// None is a picture with nothing on it.
func None() Things { return Things{Aim: -1, Pose: -1, Shadow: -1, Gauge: -1, Mark: NoMark} }

// Show puts the things on the picture, the lowest first.
func (scr *Screen) Show(at Things) {
	if at.PinH > 0 {
		scr.pin(at.PinX, at.PinY, at.PinH)
	}
	if at.Pose >= 0 {
		scr.golfer(at.Pose, at.GolferX, at.GolferY)
	}
	if at.Aim >= 0 {
		left, top := at.AimAt()
		scr.Stamp(left, top, AimArt, Keep, false)
	}
	if at.Size > 0 {
		if at.Shadow >= 0 {
			scr.Stamp(at.BallX, at.Shadow, Art{"oooo"}, Keep, false)
		}
		left, top, art := BallAt(at.BallX, at.BallY, at.Size)
		scr.Stamp(left-1, top-1, art, Keep, false)
	}
	if at.Gauge >= 0 {
		scr.gauge(at.Gauge, at.Mark)
	}
}

// PinNear is the height a pin is near at: its pole is two dots wide.
const PinNear = 24

// FlagRows is the flag's rows; its top one is as many dots long and two more.
func FlagRows(high int) int { return min(10, max(2, high/3)) }

func (scr *Screen) pin(col, foot, high int) {
	high = min(high, foot+1)
	pole := "o#o"
	if high >= PinNear {
		pole = "o##o"
	}
	for up := 0; up < high; up++ {
		scr.Stamp(col-1, foot-up, Art{pole}, Keep, false)
	}
	rows := FlagRows(high)
	var flag Art
	for down := 0; down < rows; down++ {
		text := ""
		for idx := 0; idx < rows+2-down; idx++ {
			text += "#"
		}
		flag = append(flag, text+"o")
	}
	scr.Stamp(col+len(pole)-2, foot-high+1, flag, scr.Mode.Flag, true)
}

// BallArt is the ball at each size, the dark all round it.
var BallArt = []Art{
	{".oo.", "o##o", ".oo."},
	{".ooo.", "o###o", "o###o", ".ooo."},
	{".oooo.", "o####o", "o####o", "o####o", "o####o", ".oooo."},
}

// BallAt is the ball's art at a size, and where its lit dots begin.
func BallAt(col, row, size int) (left, top int, art Art) {
	art = BallArt[min(size, len(BallArt))-1]
	wide, high := len(art[1])-2, len(art)-2
	if size >= 3 {
		col--
	}
	col = max(0, min(col, PicW-wide))
	return col, row - high + 1, art
}

// AimArt is the aim mark: an arrow pointing up at where the shot is aimed.
var AimArt = Art{
	".....o.....",
	"....o#o....",
	"...o###o...",
	"..o#####o..",
	".o#######o.",
	"o#########o",
	"oooo###oooo",
	"...o###o...",
	"...o###o...",
	"...ooooo...",
}

// AimAt is its left and its top: under the row it slides along and under the
// pin's foot, so that it hides neither. It is the same all through a scene.
func (at *Things) AimAt() (left, top int) {
	row := at.AimRow
	if at.PinH > 0 {
		row = max(row, at.PinY)
	}
	return at.Aim/4 - 5, min(row+2, PicH-len(AimArt)) &^ 1
}

// The swing gauge: two bytes of the picture's left. Its zones begin on even
// lines. Its height is the square root of the power.
const (
	GaugeByte = 1
	GaugeFull = 120 // rows from the line to 100%
	GaugeMax  = 132 // ...to the top: 121%
	GaugeLow  = 39  // rows under the line
	GaugeZero = 146 // the line's row
	GaugeHalf = 85  // 50%'s
)

// ticks are 10%, 20% ... 90%'s rows, without 50%'s.
var ticks = map[int]bool{38: true, 54: true, 66: true, 76: true, 93: true, 100: true, 107: true, 114: true}

// GaugeRow is the dots `up` rows above the line.
func GaugeRow(up, level, mark int) string {
	const line, empty, full, tick, gap = "############", "#..........#", "#.########.#", "###......###", "#.###..###.#"
	switch {
	case up == mark || up == mark+1 || up == mark+2:
		return line
	case up == GaugeMax || up == -GaugeLow || up == 0 || up == 1 || up == GaugeFull || up == GaugeHalf:
		return line
	case up > 0 && up <= level:
		if ticks[up] {
			return gap
		}
		return full
	case ticks[up]:
		return tick
	case up > GaugeFull: // hatched: how far there is to go too far
		if up&1 != 0 {
			return "#.#.#.#.#..#"
		}
		return "#..#.#.#.#.#"
	}
	return empty
}

func (scr *Screen) gauge(level, mark int) {
	for up := GaugeMax; up >= -GaugeLow; up-- {
		row := GaugeZero - up
		hue := scr.Mode.Zones[1]
		if row < GaugeZero-GaugeFull {
			hue = scr.Mode.Zones[0]
		} else if row >= GaugeZero {
			hue = scr.Mode.Zones[2]
		}
		for idx, text := 0, GaugeRow(up, level, mark); idx < 2; idx++ {
			scr.Byte[PicY+row][GaugeByte+idx] = hue[row&1] | rowBits(text[idx*CellW:(idx+1)*CellW])
		}
	}
}
