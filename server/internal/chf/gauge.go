package chf

// The swing gauge stands in the picture's left eight columns, with a strip
// of the rows' own pale colour beside it that its falling mark moves in and
// that keeps its green off the rough's. Its zones are the console's three
// colours: the overswing red, the swing green, the zone under the line
// blue.
//
// The gauge itself is every client's (view.h): GaugeFull rows from the line
// to 100%, GaugeMax to its top, GaugeLow under the line. Here those rows
// are drawn 31 to 90 above the line and 7 to 30 under it.
const (
	GaugeFull  = 90 // rows from the line to 100%
	GaugeMax   = 99 // ...to the top: an overswing
	GaugeLow   = 30 // rows under the line
	GaugeLine  = 37 // the picture's row the line is on
	GaugeTop   = 3  // ...and the gauge's first
	GaugeEnd   = 44 // ...and its last
	GaugeW     = 8  // its width, pixels
	GaugeStrip = 4  // ...and the pale strip's, beside it

	gaugeBody  = 31 // the picture's rows from the line to 100%
	gaugeUnder = 7  // ...and under the line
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
// row, a bit a pixel: its two rails; a dash at each tenth of the power; a
// line across at the line, at 100% and at 50%; and a hatch in the zones
// over and under. The line itself is the first of the blue.
func GaugeEmpty(row int) byte {
	switch {
	case row < GaugeTop || row > GaugeEnd:
		return 0
	case row == GaugeLine || row == GaugeRow(GaugeFull) || row == GaugeRow(GaugeTicks[4]):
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
		switch bits {
		case 0x81:
			return 0xFF
		case 0xBD: // a tenth: a short gap
			return 0xC3
		}
		return 0 // 50% and 100%: right across
	}
	return bits
}

// GaugeInk is the value the gauge is drawn in on the picture's row.
func GaugeInk(row int) uint8 {
	switch {
	case row < GaugeRow(GaugeFull):
		return Red
	case row >= GaugeLine:
		return Blue
	}
	return Green
}

// Gauge draws the gauge filled to level, with the falling mark at height
// mark (rows above the line; under it, negative; hasMark false: none).
func (scr *Screen) Gauge(level, mark int, hasMark bool) {
	at := -9
	if hasMark {
		at = GaugeRow(max(-GaugeLow, min(GaugeMax, mark)))
	}
	for row := GaugeTop - 1; row <= GaugeEnd+1 && row < PicH; row++ {
		bits, ink := GaugeByte(row, level), GaugeInk(row)
		for col := 0; col < GaugeW+GaugeStrip; col++ {
			value := uint8(Pale)
			switch {
			case col < GaugeW && bits&(0x80>>col) != 0:
				value = ink
			case col > GaugeW && (row == at || row == at-1 && col > GaugeW+1 || row == at+1 && col > GaugeW+1):
				value = Blue // a point to the left, three rows
			}
			scr.dot(col, row, value)
		}
	}
}
