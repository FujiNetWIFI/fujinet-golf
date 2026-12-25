package vcs

// The swing gauge is a player at double width, upright at the picture's
// left: sixteen colour clocks wide, a row of it a row of the picture. Its
// zones are colours down the screen (the player's colour is loaded for
// each row): over 100% red, the swing yellow, under the line blue.
//
// The gauge itself is every client's (view.h): GaugeFull rows from the
// line to 100%, GaugeMax to its top, GaugeLow under the line. Here those
// are drawn 38 rows to 90 above the line and 9 to 30 under it, in the
// upper two zones: the third zone's players are the golfer's, and the row
// before it is where they are set down.
const (
	GaugeFull = 90 // rows from the line to 100%
	GaugeMax  = 99 // ...to the top: an overswing
	GaugeLow  = 30 // rows under the line
	GaugeLine = 45 // the picture's row the line is on
	GaugeLeft = 8  // its left colour clock
	GaugeWide = 2  // colour clocks a bit

	gaugeBody  = 38 // the picture's rows from the line to 100%
	gaugeUnder = 9  // ...and under the line
)

// GaugeRow is the picture's row a height of the gauge is drawn on: rows
// above the line (to GaugeMax), or under it (negative, to -GaugeLow).
func GaugeRow(height int) int {
	if height >= 0 {
		return GaugeLine - (height*gaugeBody+GaugeFull/2)/GaugeFull
	}
	return GaugeLine + (-height*gaugeUnder+GaugeLow/2)/GaugeLow
}

// GaugeTop and GaugeEnd are the gauge's first row and its last.
var GaugeTop, GaugeEnd = GaugeRow(GaugeMax), GaugeRow(-GaugeLow)

// GaugeTicks is the gauge's height at 10%, 20% ... 90% of the power: 90
// times the square root.
var GaugeTicks = [9]int{28, 40, 49, 57, 64, 70, 75, 80, 85}

// GaugeEmpty is a row of the gauge with nothing in it, by the picture's
// row: its two rails; a dash at each tenth of the power; a line across at
// 100% and at 50%; a hatch in the zone over 100%. The kernel has the fill
// (nothing above the level's row, solid from it down) and this: a row is
// the two exclusive-ORed, so what the empty gauge draws shows in the fill
// as a gap. From the line down the empty gauge draws nothing, and the fill
// is always there: the zone under the line is solid. Past the gauge's last
// row the empty gauge is solid: it takes the fill away.
func GaugeEmpty(row int) byte {
	switch {
	case row < GaugeTop:
		return 0
	case row > GaugeEnd:
		return 0xFF
	case row >= GaugeLine:
		return 0
	case row == GaugeRow(GaugeFull) || row == GaugeRow(GaugeTicks[4]):
		return 0xFF
	case row < GaugeRow(GaugeFull):
		if row&1 != 0 {
			return 0xD5
		}
		return 0xAB
	}
	for _, tick := range GaugeTicks {
		if GaugeRow(tick) == row {
			return 0xBD
		}
	}
	return 0x81
}

// The falling mark is a block at the gauge's right, a row high, in its
// row's colour: the gauge's player's missile.
const (
	MarkLeft = GaugeLeft + 8*GaugeWide + 1
	MarkWide = 8
)

// GaugeByte is the gauge's row on the picture's row with the gauge filled
// to level (rows above the line): the fill, exclusive-OR the empty gauge.
func GaugeByte(row, level int) byte {
	var fill byte
	if row >= GaugeRow(max(0, min(level, GaugeMax))) {
		fill = 0xFF
	}
	return fill ^ GaugeEmpty(row)
}

// GaugeHue is the colour of the gauge's row on the picture's row.
func GaugeHue(row int) uint8 {
	switch {
	case row < GaugeRow(GaugeFull):
		return Over
	case row >= GaugeLine:
		return Under
	}
	return Swing
}

// Swinging puts the gauge on the screen, filled to level, with the falling
// mark at height mark (rows above the line; under it, negative). hasMark
// false: no mark. The gauge is player 0 in the upper zones, and the mark
// its missile: so while the gauge shows, the flag (whose row's cycles the
// gauge takes) and the aim mark (whose missile the mark is) are not drawn.
// The pole is.
func (scr *Screen) Swinging(level, mark int, hasMark bool) {
	scr.Flag, scr.Dot = Thing{}, Thing{}
	scr.Gauge = Thing{Left: GaugeLeft, Wide: GaugeWide, Span: 8}
	for row := GaugeTop; row <= GaugeEnd; row++ {
		scr.Gauge.Bits[row], scr.Gauge.Hue[row] = uint16(GaugeByte(row, level)), GaugeHue(row)
	}
	if hasMark {
		row := GaugeRow(max(-GaugeLow, min(GaugeMax, mark)))
		scr.Dot = Thing{Left: MarkLeft, Wide: MarkWide, Span: 1}
		scr.Dot.rows(row, row, 1, GaugeHue(row))
	}
}
