package zx

// The swing gauge, upright in one column of cells. Its zones end where
// cells do, so each keeps its own colours: a cell of red over 100%, eleven
// green up from the line, four blue under it, the line itself white on the
// blue's first row. Its height is the square root of the power
// (src/platform-specific/view.h): a tick every 10%, a thick line at 50%.
const (
	GaugeCol  = 1                // the column of cells
	GaugeFull = 88               // rows from the line to 100%
	GaugeMax  = 96               // ...to the top: (96/88) squared is 119%
	GaugeLow  = 31               // rows under the line
	GaugeZero = 104              // the line's row
	GaugeTop  = 1                // the first row of cells
	GaugeLine = GaugeZero / Cell // the line's row of cells
	GaugeHalf = 5                // the row of cells with the 50% line
)

// ticks are the rows at 10%, 20% ... 90%: 88 times the square root.
var ticks = map[int]bool{28: true, 39: true, 48: true, 56: true, 68: true, 74: true, 79: true, 83: true}

// The gauge's rows, a byte each: two rails and what is between them.
const (
	RowEmpty = 0x81
	RowFull  = 0xFF
	RowTick  = 0xBD
	RowMark  = 0x00 // the falling mark in the filled part: a gap through the rails
)

// GaugeAttr is the attribute of the gauge's cell at a row of cells.
func GaugeAttr(row int) byte {
	switch {
	case row < GaugeTop+1:
		return Attr(Red, Black)
	case row == GaugeHalf:
		return Attr(Yellow, Black)
	case row >= GaugeLine:
		return Attr(White, Blue)
	}
	return Attr(Green, Black)
}

// GaugeRow is the row `up` rows above the line of the gauge filled `level`
// rows, its falling mark at `mark`.
func GaugeRow(up, level, mark int) byte {
	empty := byte(RowEmpty)
	switch {
	case up == 0 || up == GaugeFull || up == 62 || up == 63:
		empty = RowFull
	case up > GaugeFull: // hatched
		empty = 0xAB
		if up&1 != 0 {
			empty = 0xD5
		}
	case ticks[up]:
		empty = RowTick
	}
	row := empty
	if up > 0 && up <= level { // filled: a tick or a line in it is a gap
		row = RowFull
		if empty == RowTick || empty == RowFull {
			row = RowEmpty
		}
	}
	if up == mark || up == mark+1 {
		row = RowFull
		if up > 0 && up <= level {
			row = RowMark
		}
	}
	return row
}

func (sq *Square) gauge(at *Things, col, row int) {
	if at.Gauge < 0 || col != GaugeCol || row < GaugeTop {
		return
	}
	sq.Attr = GaugeAttr(row)
	for line := range sq.Bits {
		sq.Bits[line] = GaugeRow(GaugeZero-row*Cell-line, at.Gauge, at.Mark)
	}
}
