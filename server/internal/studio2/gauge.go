package studio2

// The swing gauge stands at the picture's left, eight dots wide with its
// halo: dark rails on a lit ground. The heights are every client's
// (src/tms9918/view.h's): GaugeFull from the line to 100%, GaugeMax to the
// top, GaugeLow under the line.
const (
	GaugeFull = 90
	GaugeMax  = 99
	GaugeLow  = 30
	GaugeLine = 76 // the picture's row the line is on
	GaugeW    = 8

	gaugeBody  = 64 // the rows from the line to 100%
	gaugeUnder = 16 // ...and under the line
)

// GaugeRow is the picture's row of a height over the line (or under it).
func GaugeRow(height int) int {
	if height >= 0 {
		return GaugeLine - (height*gaugeBody+GaugeFull/2)/GaugeFull
	}
	return GaugeLine + (-height*gaugeUnder+GaugeLow/2)/GaugeLow
}

// GaugeTicks is the gauge's height at 10%, 20% ... 90% of the power.
var GaugeTicks = [9]int{28, 40, 49, 57, 64, 70, 75, 80, 85}

// GaugeByte is a row of the gauge filled to level, the high bit its left
// dot, a set bit lit. Empty it is lit, its overswing a check and the zone
// under the line stripes; the fill is dark, the ticks showing in it.
func GaugeByte(row, level int) byte {
	top, full, foot := GaugeRow(GaugeMax), GaugeRow(GaugeFull), GaugeRow(-GaugeLow)
	const edge = 0x81 // the halo; the rails are the dots inside it
	switch {
	case row < top-2 || row > foot+2:
		return 0
	case row == top-2 || row == foot+2:
		return 0xFF
	case row == top-1 || row == foot+1:
		return edge
	}
	inside := byte(0x3C)
	filled := level > 0 && row < GaugeLine && row >= GaugeRow(min(level, GaugeMax))
	switch {
	case row == GaugeLine || row == full:
		return edge
	case row < full:
		inside = 0x28
		if row&1 != 0 {
			inside = 0x14
		}
	case row > GaugeLine:
		if row&2 != 0 {
			inside = 0
		}
	case row == GaugeRow(GaugeTicks[4]):
		return edge | btoi(filled)*0x3C
	default:
		for _, tick := range GaugeTicks {
			if row == GaugeRow(tick) {
				inside = 0x0C
			}
		}
	}
	if filled {
		if row < full {
			inside = 0
		} else {
			inside ^= 0x3C
		}
	}
	return edge | inside
}

func btoi(yes bool) byte {
	if yes {
		return 1
	}
	return 0
}

// Gauge draws the gauge filled to level, with the falling mark at height
// mark when falling.
func (scr *Screen) Gauge(level, mark int, falling bool) {
	for row := 0; row < PicH; row++ {
		if row < GaugeRow(GaugeMax)-2 || row > GaugeRow(-GaugeLow)+2 {
			continue
		}
		bits := GaugeByte(row, level)
		for col := 0; col < GaugeW; col++ {
			scr.Plot(col, row, bits>>(7-col)&1 != 0)
		}
	}
	if falling {
		scr.Stamp(GaugeW-1, GaugeRow(mark)-2, MarkShape)
	}
}

// MarkShape is the falling mark: a dark arrow at the gauge's right.
var MarkShape = []string{".oooo", "oo##o", "####o", "oo##o", ".oooo"}
