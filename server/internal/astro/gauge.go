package astro

import "fujigolf/internal/proto"

// The swing gauge stands in the picture's left eight pixels. While it is
// up the colour boundary is at its right edge for all the picture, and
// the left four registers are the gauge's own, from the first band to
// the picture's end: black, and its three zones' colours, the
// overswing's, the swing's and the one under the line. The picture right of it is then shown in the right-hand registers
// alone: what a band's left-hand ones would have shown comes out in the
// same slot of the right's, which is the same ink wherever both sides
// hold it (the server sees to that), so the picture beside the gauge
// keeps its colours but for an ink only the left had.
//
// The gauge itself is every client's (view.h): GaugeFull rows from the
// line to 100%, GaugeMax to its top, GaugeLow under the line. Here those
// rows are drawn 38 to 90 above the line and 9 to 30 under it.
const (
	GaugeFull = 90 // rows from the line to 100%
	GaugeMax  = 99 // ...to the top: an overswing
	GaugeLow  = 30 // rows under the line
	GaugeLine = 45 // the picture's row the line is on
	GaugeTop  = 3  // ...and the gauge's first
	GaugeEnd  = 54 // ...and its last
	GaugeW    = 8  // its width, pixels
	GaugeCols = GaugeW / 4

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

// GaugeTicks is the gauge's height at 10%, 20% ... 90% of the power: 90
// times the square root.
var GaugeTicks = [9]int{28, 40, 49, 57, 64, 70, 75, 80, 85}

// GaugeEmpty is a row of the gauge with nothing in it, by the picture's
// row, a bit a pixel: its two rails; a dash at each tenth of the power; a
// line across at the line, at 100% and at 50%; and a hatch in the zones
// over and under.
func GaugeEmpty(row int) byte {
	half := GaugeRow(GaugeTicks[4])
	switch {
	case row < GaugeTop || row > GaugeEnd:
		return 0
	case row == GaugeLine || row == GaugeRow(GaugeFull) || row == half:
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

// GaugeZone is the zone of the picture's row: 0 over 100%, 1 the swing, 2
// under the line.
func GaugeZone(row int) int {
	switch {
	case row < GaugeRow(GaugeFull):
		return 0
	case row > GaugeLine:
		return 2
	}
	return 1
}

// The gauge's pixel values and the left's registers while it is up. Black
// is value 0, as in the rows of words and the blank lines between them and
// the picture, which the left's registers show too; and value 1's
// register is black as well, because the margins show value 0 or value 1
// (the server's bands say which, and go on saying while the gauge is up,
// so the right-hand margin stays what it was and the left-hand one is
// black). That leaves two registers for three zones: the swing's green
// has value 2's, and value 3's is the overswing's red from the top of the
// picture and the blue of the zone under the line from a band on, the
// first that begins in the rows where only the green is on the screen
// (GaugeMidFrom to GaugeMidTo: the server always makes one there).
const (
	GaugeSwing   = 2  // the swing zone's value
	GaugeEnds    = 3  // the other two zones'
	GaugeMidFrom = 10 // two rows under the last of the overswing's
	GaugeMidTo   = 44 // the last row of the swing's zone
)

// gaugeMid is the row of the band from which the ends' register is the
// blue: the first that begins in GaugeMidFrom to GaugeMidTo.
func (scr *Screen) gaugeMid() int {
	for _, band := range scr.Bands {
		if band.Row >= GaugeMidFrom && band.Row <= GaugeMidTo {
			return band.Row
		}
	}
	return PicH
}

// Gauge puts the gauge up, filled to level, with the falling mark at
// height mark (rows above the line; under it, negative; hasMark false:
// none). The mark is four pixels of white beside the gauge, two rows.
func (scr *Screen) Gauge(level, mark int, hasMark bool) {
	mid := scr.gaugeMid()
	scr.gauge = true
	for row := 0; row < PicH; row++ {
		regs := &scr.Line[PicLine+row]
		regs.Split = GaugeCols
		regs.Colour[4], regs.Colour[5] = Black, Black
		regs.Colour[4+GaugeSwing] = scr.Look.Zone[1]
		regs.Colour[4+GaugeEnds] = scr.Look.Zone[0]
		if row >= mid {
			regs.Colour[4+GaugeEnds] = scr.Look.Zone[2]
		}
		bits := GaugeByte(row, level)
		for col := 0; col < GaugeW; col++ {
			value := uint8(0)
			if bits&(0x80>>col) != 0 {
				value = GaugeEnds
				if GaugeZone(row) == 1 {
					value = GaugeSwing
				}
			}
			scr.Plot(col, PicLine+row, value)
		}
	}
	if hasMark {
		scr.GaugeMark(mark)
	}
}

// GaugeMark draws the gauge's mark at a height (the client draws it over
// everything else on the picture: last).
func (scr *Screen) GaugeMark(mark int) {
	at := GaugeRow(max(-GaugeLow, min(GaugeMax, mark)))
	for row := at - 1; row <= at; row++ {
		for col := GaugeW; col < GaugeW+4; col++ {
			scr.dot(col, row, proto.InkWhite)
		}
	}
}

// GaugeLeft is what the left's four registers hold while the gauge is up,
// by slot, till the blue's band: black, black (the margins'), the swing's
// green, the overswing's red.
func (lk *Look) GaugeLeft() (left [4]uint8) {
	left[GaugeSwing], left[GaugeEnds] = lk.Zone[1], lk.Zone[0]
	return left
}

// GaugeTable is the picture's bands as the client's table has them while
// the gauge is up (Table's two parts, changed where they stand, so that
// the interrupts go through them as ever): the left's registers are the
// gauge's from the first band down, so a write to one of the left's
// colours writes what the gauge has there (nothing changes by it); the
// first such write of the bands that begin at GaugeMidFrom or under is
// made the write of the blue to slot 3, and those after it to that slot
// write the blue; and a write to the boundary keeps the margins' value and
// puts the boundary at the gauge's edge.
func (scr *Screen) GaugeTable() (top [9]uint8, rest []uint8) {
	top, rest = Table(scr.Bands, scr.Look, scr.Seat)
	left := scr.Look.GaugeLeft()
	for slot := 0; slot < 4; slot++ {
		top[3-slot] = left[slot]
	}
	top[8] = top[8]&0xC0 | GaugeCols
	scan, blue := int(rest[0]), false
	for at := 1; at < len(rest); {
		count := int(rest[at])
		for write := 0; write < count; write++ {
			port, value := &rest[at+1+2*write], &rest[at+2+2*write]
			switch {
			case *port == PortSplit:
				*value = *value&0xC0 | GaugeCols
			case *port >= PortColour+4:
				late := scan >= BandScan(GaugeMidFrom)
				if late && !blue {
					blue, *port = true, PortColour+4+GaugeEnds
				}
				*value = left[*port-PortColour-4]
				if late && *port == PortColour+4+GaugeEnds {
					*value = scr.Look.Zone[2]
				}
			}
		}
		scan = int(rest[at+1+2*count])
		at += 2 + 2*count
	}
	return top, rest
}

// GaugeUnsure marks the pixels whose colour, while the gauge is up, is
// the right's register's before a band's write to it or after, as the
// write comes: those of the picture left of a band's split, in the two
// rows before a band that writes the right's register of their value.
// (Without the gauge they show the left's, which no write changes while
// they are on the screen.) A bool a pixel of the screen's 160 columns,
// line after line, as Shown's.
func (scr *Screen) GaugeUnsure() []bool {
	out := make([]bool, Lines*PicW)
	for num := 1; num < len(scr.Bands); num++ {
		was, now := scr.Bands[num-1], scr.Bands[num]
		for row := max(0, now.Row-2); row < min(now.Row, PicH); row++ {
			band := scr.band(row)
			for col := GaugeW; col < band.Split*4 && col < PicW; col++ {
				value := scr.At(col, PicLine+row)
				if scr.Look.Colour(was.Right[value], scr.Seat) != scr.Look.Colour(now.Right[value], scr.Seat) {
					out[(PicLine+row)*PicW+col] = true
				}
			}
		}
	}
	return out
}
