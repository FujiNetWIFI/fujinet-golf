package intv

// The swing gauge is the picture's left column of cards, each its own GRAM
// card (GramGauge and on, top to bottom) drawn in its zone's colour on
// black: the overswing's card red, the swing's seven green, the two under
// the line blue. So the zones meet where cards do: 100% is the top of the
// second card, the line the foot of the eighth.
//
// The gauge itself is every client's (view.h): GaugeFull rows from the
// line to 100%, GaugeMax to its top, GaugeLow under the line. Here those
// rows are drawn 55 to 90 above the line and 16 to 30 under it.
const (
	GaugeFull = 90 // rows from the line to 100%
	GaugeMax  = 99 // ...to the top: an overswing
	GaugeLow  = 30 // rows under the line
	GaugeLine = 63 // the picture's row the line is on
	GaugeTop  = 2  // ...and the gauge's first

	gaugeBody  = 55 // the picture's rows from the line to 100%
	gaugeUnder = 16 // ...and under the line
)

// GaugeRow is the picture's row a height of the gauge is drawn on: rows
// above the line (to GaugeMax), or under it (negative, to -GaugeLow).
func GaugeRow(height int) int {
	if height >= 0 {
		return GaugeLine - (height*gaugeBody+GaugeFull/2)/GaugeFull
	}
	return GaugeLine + (-height*gaugeUnder+GaugeLow/2)/GaugeLow
}

// GaugeTicks is the gauge's height at 10%, 20% ... 90% of the power: 90
// times the square root.
var GaugeTicks = [9]int{28, 40, 49, 57, 64, 70, 75, 80, 85}

// GaugeEmpty is a row of the gauge with nothing in it, by the picture's
// row: its two rails; a dash at each tenth of the power; a line across at
// the line, at 100% and (two rows) at 50%; and a hatch in the zones over
// and under.
func GaugeEmpty(row int) byte {
	half := GaugeRow(GaugeTicks[4])
	switch {
	case row < GaugeTop || row >= PicH:
		return 0
	case row == GaugeLine || row == GaugeRow(GaugeFull) || row == GaugeRow(GaugeFull)-1 || row == half || row == half+1:
		return 0xFF
	case row < GaugeRow(GaugeFull) || row > GaugeLine:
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

// GaugeByte is the gauge's row on the picture's row with the gauge filled
// to level (rows above the line): the fill is solid, and what the empty
// gauge draws there shows in it as a gap.
func GaugeByte(row, level int) byte {
	bits := GaugeEmpty(row)
	if level > 0 && row >= GaugeRow(min(level, GaugeMax)) && row < GaugeLine {
		if bits == 0x81 {
			return 0xFF
		}
		return 0x81
	}
	return bits
}

// GaugeColour is the colour of the gauge's card in the picture's row of
// cards `cell`.
func GaugeColour(cell int) uint8 {
	switch {
	case cell == 0:
		return Red
	case cell*8 > GaugeLine:
		return Blue
	}
	return Green
}

// Gauge puts the gauge over the picture's left column, filled to level,
// with the falling mark at height mark (rows above the line; under it,
// negative). hasMark false: no mark.
func (scr *Screen) Gauge(level, mark int, hasMark bool) {
	for cell := 0; cell < PicRows; cell++ {
		for row := 0; row < 8; row++ {
			scr.Gram[GramGauge+cell][row] = GaugeByte(cell*8+row, level)
		}
		scr.Card(PicRow+cell, 0, GramGauge+cell, GaugeColour(cell), Black)
	}
	scr.Mobs[MobMark] = Mob{}
	if hasMark {
		mark = max(-GaugeLow, min(GaugeMax, mark))
		scr.Mobs[MobMark] = Mob{XReg: uint16(mobEdge) | MobVisible,
			YReg: uint16(GaugeRow(mark)+picTop+mobEdge) | MobRow1, Attr: MobAttr(GramMark, White)}
	}
}
