package ibmpc

// The swing gauge: a column twelve pixels wide near the picture's left
// edge, after the same plan on every machine: an overswing zone on top, the
// swing's zone with a tick every tenth of the power (its height the
// power's square root) and lines at the half and the whole, and a zone
// under the line where the falling mark is caught late. A row of it is one
// of a few kinds in its zone's colour; the game says which (src/msdos
// view.c, as src/apple2's).
const (
	GaugeX = 4  // its left edge
	GaugeW = 12 // a rail, ten pixels, a rail
)

const (
	GaugeEmpty  = iota // the two rails
	GaugeFill          // the rails, the zone's colour between
	GaugeTick          // the rails and a dash: a tenth of the power
	GaugeLine          // a line across: the line, 50%, 100%, the falling mark
	GaugeHatchA        // the zones over and under: their colour, hatched
	GaugeHatchB
	GaugeKinds
)

// The gauge's zones, top to bottom.
const (
	ZoneOver  = iota // past 100%: red
	ZoneSwing        // green
	ZoneUnder        // under the line: blue
	GaugeZones
)

// The gauge's rows, in rows of the picture (src/platform-specific/view.h).
const (
	BarG    = 90  // from the line to 100%
	BarMax  = 99  // ...to the top
	BarLow  = 30  // rows under the line
	BarZero = 102 // the line's row
)

// GaugeTicks is the rows above the line of 10% to 90% of the power.
var GaugeTicks = [9]int{28, 40, 49, 57, 64, 70, 75, 80, 85}

// GaugeRow is a row of the gauge: its twelve pixel values.
func (m Mode) GaugeRow(zone, kind int) [GaugeW]uint8 {
	t := m.Things()
	var px [GaugeW]uint8
	for i := range px {
		px[i] = t.Hollow
	}
	px[0], px[GaugeW-1] = t.Rail, t.Rail
	ink := t.Zone[zone]
	switch kind {
	case GaugeFill:
		for i := 1; i < GaugeW-1; i++ {
			px[i] = ink
		}
	case GaugeTick:
		for i := 3; i < GaugeW-3; i++ {
			px[i] = t.Tick
		}
	case GaugeLine:
		for i := range px {
			px[i] = t.Tick
		}
	case GaugeHatchA, GaugeHatchB:
		for i := 1; i < GaugeW-1; i++ {
			if (i&1 == 1) == (kind == GaugeHatchA) {
				px[i] = ink
			}
		}
	}
	return px
}

// GaugeAt is the zone and kind of the row h rows above the line (under
// it: negative) with the gauge filled to level rows: the client's rule.
func GaugeAt(h, level int) (zone, kind int) {
	zone, kind = ZoneSwing, GaugeEmpty
	switch {
	case h < 0:
		zone, kind = ZoneUnder, GaugeHatchB
		if h&1 != 0 {
			kind = GaugeHatchA
		}
	case h == 0 || h == BarG || h == 64 || h == 63:
		kind = GaugeLine
	case h == BarG+1:
		zone, kind = ZoneOver, GaugeLine
	case h > BarG:
		zone, kind = ZoneOver, GaugeHatchB
		if h&1 != 0 {
			kind = GaugeHatchA
		}
	default:
		for _, t := range GaugeTicks {
			if t == h {
				kind = GaugeTick
			}
		}
	}
	if h > 0 && h <= level { // filled: solid, a tick or a line in it a gap
		if kind == GaugeEmpty || kind >= GaugeHatchA {
			kind = GaugeFill
		} else {
			kind = GaugeEmpty
		}
		if h > BarG {
			zone = ZoneOver
		} else {
			zone = ZoneSwing
		}
	}
	return zone, kind
}

// Gauge draws the gauge on the screen, filled to level rows above the
// line; mark is the falling mark's row above the line (-128: none).
func (s *Screen) Gauge(level, mark int) {
	for h := -BarLow; h <= BarMax; h++ {
		z, k := GaugeAt(h, level)
		if h == mark {
			if h > 0 && h <= level {
				z, k = ZoneSwing, GaugeEmpty
			} else {
				k = GaugeLine
			}
		}
		for i, v := range s.GaugeRow(z, k) {
			s.Dot(GaugeX+i, BarZero-h, v)
		}
	}
}
