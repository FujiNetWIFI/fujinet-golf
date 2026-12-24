package h19

// What the client draws over the picture itself. A thing takes the cells
// it is in: the character under it goes, and comes back when it moves on.
// Over a white cell a thing is drawn in reverse video, so it is black
// there.

func (scr *Screen) pic(row, col int) *Cell {
	if row < 0 || row >= PicRows || col < 0 || col >= PicCols {
		return nil
	}
	return &scr.Want[PicRow+row][PicCol+col]
}

func (scr *Screen) over(row, col int, char Cell) {
	if spot := scr.pic(row, col); spot != nil {
		if *spot == Solid {
			char ^= Rev
		}
		*spot = char
	}
}

// Ball puts the ball at pixel x, y of the picture: a disc when it is near
// (size 2 or more), else the quarter of its cell it is in.
func (scr *Screen) Ball(xpos, ypos, size int) {
	if xpos < 0 || ypos < 0 {
		return
	}
	char := Dot
	if size < 2 {
		char = Quad[1<<(ypos&1*2+xpos&1)]
	}
	scr.over(ypos/2, xpos/2, char)
}

// Pin puts the pin with its foot at pixel x, y and `tall` pixels high: the
// pole a line down the half of the cell it is in, and the flag a corner
// beside its top, on the side the pole's line touches.
func (scr *Screen) Pin(xpos, ypos, tall int) {
	if tall <= 0 {
		return
	}
	top := max(0, (ypos-tall+1)/2)
	pole, flag, side := Left, TriRgt, -1
	if xpos&1 != 0 {
		pole, flag, side = Right, TriLft, 1
	}
	for row := top; row <= ypos/2; row++ {
		scr.over(row, xpos/2, pole)
	}
	scr.over(top, xpos/2+side, flag)
}

// Aim puts the aim mark: an arrow down at the cell over row `row` of
// pixels (the horizon, or the cup's row), at x quarter pixels.
func (scr *Screen) Aim(quarters, row int) {
	scr.over(max(0, row/2-1), quarters/8, South)
}

// Golfer is the golfer's five poses (src/play.c's): at the ball, the club
// half way back, at the top, coming through the ball, and at the finish.
// Each is rows of the cells he is made of, the terminal's line characters;
// the ball is one cell to the right of the last row's end. A space leaves
// the picture as it is.
var Golfer = [][]string{
	{ // at the ball
		"  O   ",
		"  `y  ",
		"  ` y ",
		" x y y",
		"x   y ",
	},
	{ // the club half way back
		"  O   ",
		"aa`   ",
		"  `   ",
		" x y  ",
		"x   y ",
	},
	{ // at the top
		"y O   ",
		" y`   ",
		"  `   ",
		" x y  ",
		"x   y ",
	},
	{ // through the ball
		"  O   ",
		"  `y  ",
		"  ` y ",
		" x y y",
		"x   y ",
	},
	{ // the finish
		"  O  x",
		"  `ax ",
		"  `   ",
		" x y  ",
		"x   y ",
	},
}

// GolferW is the width of his box of cells; the ball is in the column
// after it, on his last row.
const GolferW = 6

// Man puts the golfer, in a pose, by a ball at pixel x, y.
func (scr *Screen) Man(pose, xpos, ypos int) {
	if pose < 0 || pose >= len(Golfer) || xpos < 0 {
		return
	}
	art := Golfer[pose]
	for idx, line := range art {
		for pos := 0; pos < len(line); pos++ {
			if line[pos] != ' ' {
				scr.over(ypos/2-len(art)+1+idx, xpos/2-GolferW+pos, Cell(line[pos]))
			}
		}
	}
}

// The swing gauge: three columns at the panel's edge next to the picture,
// the picture's 22 rows tall: the falling mark's, the bar's, the ticks'. A
// row is two steps; a step is three of the game's units
// (src/platform-specific/view.h: 90 to 100%, 99 to the top, 30 under the
// line), so the line is five rows up from the bottom, 100% fifteen rows
// over it and the top a row and a half over that. The bar is grey from the
// line to 100%, hatched over that (the overswing) and striped under the
// line (where the falling mark is caught late); what is filled is white.
const (
	GaugeCol   = PanelCol + PanelCols - 3 // the mark's column
	GaugeUnit  = 3                        // the game's units a step
	GaugeLine  = 10                       // steps from the bottom to the line
	GaugeFull  = 30                       // steps from the line to 100%
	GaugeTop   = 33                       // ...to the top
	gaugeSteps = PicRows * 2
)

// gaugeAt is the row of the screen a step over the line is in, and whether
// it is that row's upper half.
func gaugeAt(step int) (int, bool) {
	above := GaugeLine + step // steps from the bottom
	return PicRow + PicRows - 1 - above/2, above&1 != 0
}

// Gauge draws the gauge filled to `level` steps over the line (0: empty),
// and the falling mark at `mark` steps over it (under the line: less than
// 0; none: NoMark).
func (scr *Screen) Gauge(level, mark int) {
	bar, ticks := GaugeCol+1, GaugeCol+2
	for row := PicRow; row < PicRow+PicRows; row++ {
		scr.Want[row][GaugeCol], scr.Want[row][bar], scr.Want[row][ticks] = Blank, Blank, Blank
	}
	for step := -GaugeLine; step < GaugeTop; step += 2 { // the zones, empty
		row, _ := gaugeAt(step)
		switch {
		case step < 0:
			scr.Want[row][bar] = Dash
		case step >= GaugeFull:
			scr.Want[row][bar] = Cross
		default:
			scr.Want[row][bar] = Check
		}
	}
	for step := 0; step < level && step < GaugeTop; step++ { // the fill
		row, upper := gaugeAt(step)
		if upper {
			scr.Want[row][bar] = Solid
		} else {
			scr.Want[row][bar] = Upper | Rev
		}
	}
	// A tick every tenth of the power, which is the height squared, at the
	// foot of its step: the row's bottom, or its middle. The line, the half
	// and the whole are arrows at the bar.
	for tenth := 0; tenth <= 10; tenth++ {
		row, upper := gaugeAt(GaugeTick(tenth))
		tick := Under
		if upper {
			tick = Dash
		}
		if tenth == 0 || tenth == 5 || tenth == 10 {
			tick = '<'
		}
		scr.Want[row][ticks] = tick
	}
	// The mark is the half of its row its step is: it falls a step every
	// other sixtieth, and a whole row at a time would show half of that.
	if mark != NoMark {
		if row, upper := gaugeAt(mark); row >= PicRow && row < PicRow+PicRows {
			scr.Want[row][GaugeCol] = Upper | Rev
			if upper {
				scr.Want[row][GaugeCol] = Upper
			}
		}
	}
}

// GaugeOf is the gauge's fill and its mark's step for the game's level and
// its cursor (rows over the line, under it less than 0; NoMark: none), as
// the client counts them: a step is GaugeUnit rows, the mark in the step
// its row is in.
func GaugeOf(level, cursor int) (int, int) {
	mark := NoMark
	if cursor != NoMark {
		mark = cursor / GaugeUnit
		if cursor < 0 {
			mark = -((GaugeUnit - 1 - cursor) / GaugeUnit)
		}
	}
	return level / GaugeUnit, mark
}

// GaugeTick is the step the tick of a tenth of the power is at: the power
// is the height squared.
func GaugeTick(tenth int) int {
	return isqrt(GaugeFull * GaugeFull * tenth / 10)
}

// NoMark is Gauge's mark when there is none.
const NoMark = -1 << 15

func isqrt(num int) int {
	root := 0
	for (root+1)*(root+1) <= num {
		root++
	}
	return root
}
