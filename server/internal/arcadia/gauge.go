package arcadia

// The swing gauge is the picture's first column of cells, with a cyan strip
// beside it that its falling mark (a sprite) moves in. Red is not one of
// the picture's four colours: the overswing is yellow, the swing green in a
// black well, the zone under the line cyan.
//
// The gauge itself is every client's (view.h): GaugeFull rows from the line
// to 100%, GaugeMax to its top, GaugeLow under the line.
const (
	GaugeFull = 90
	GaugeMax  = 99
	GaugeLow  = 30

	GaugeTop  = 4  // the picture's rows: the overswing's first,
	GaugeBody = 8  // the first of the swing's (100%),
	GaugeLine = 40 // the first under the line,
	GaugeEnd  = 48 // and the one after the last
)

// GaugeRow is how many rows of the picture over the line (GaugeLine) a
// height of the gauge fills; under it, negative.
func GaugeRow(height int) int {
	switch body, over := GaugeLine-GaugeBody, GaugeBody-GaugeTop; {
	case height > GaugeFull:
		return body + ((height-GaugeFull)*over+(GaugeMax-GaugeFull)/2)/(GaugeMax-GaugeFull)
	case height >= 0:
		return (height*body + GaugeFull/2) / GaugeFull
	default:
		return -((-height*(GaugeEnd-GaugeLine) + GaugeLow/2) / GaugeLow)
	}
}

// GaugeTicks is the gauge's height at 10%, 20% ... 90% of the power: 90
// times the square root.
var GaugeTicks = [9]int{28, 40, 49, 57, 64, 70, 75, 80, 85}

// tick says how wide a dash the gauge has on a row over the line: blocks.
func tick(up int) int {
	for num, height := range GaugeTicks {
		if GaugeRow(height) == up+1 {
			if num == 4 {
				return 3 // 50%: right across
			}
			return 1
		}
	}
	return 0
}

// GaugeCode is the gauge's cell on a row of cells, filled `rows` rows over
// the line (GaugeRow).
func GaugeCode(cellRow, rows int) uint8 {
	code := uint8(0)
	for spot := 0; spot < CellW*CellH; spot++ {
		row, col := cellRow*CellH+spot/CellW, spot%CellW
		up := GaugeLine - 1 - row
		switch {
		case row >= GaugeLine: // under the line: a hatch on cyan
			code |= OnCyan
			if (row+col)%3 == 0 {
				code |= Bit(spot)
			}
		case row >= GaugeBody: // the well, its ticks green; the fill's are black
			lit := up < rows
			if dash := tick(up); col < dash || dash == 1 && col == 2 {
				lit = !lit
			}
			if !lit {
				code |= Bit(spot)
			}
		default: // the overswing: a yellow hatch on green, then all yellow
			code |= InYellow
			if up < rows || (row+col)&1 == 0 {
				code |= Bit(spot)
			}
		}
	}
	return code
}

// GaugeStrip is the cell beside the gauge.
const GaugeStrip = OnCyan | 0x24 // its edge, a black block wide

// MarkArt is the falling mark: a point to the left.
var MarkArt = [8]uint8{0x06, 0x1E, 0x7E, 0x7E, 0x1E, 0x06}

// MarkTop is the falling mark's first line at a height of the gauge.
func MarkTop(height int) int {
	height = max(-GaugeLow, min(GaugeMax, height))
	if height >= 0 {
		return GaugeLine*4 - (height*(GaugeLine-GaugeBody)*4+GaugeFull/2)/GaugeFull - 3
	}
	return GaugeLine*4 + (-height*(GaugeEnd-GaugeLine-1)*4+GaugeLow/2)/GaugeLow - 3
}

// Gauge draws the gauge filled to level, with the falling mark at height
// mark (hasMark false: none).
func (scr *Screen) Gauge(level, mark int, hasMark bool) {
	for row := GaugeTop / CellH; row < GaugeEnd/CellH; row++ {
		scr.Cells[row*Cols] = GaugeCode(row, GaugeRow(level))
		scr.Cells[row*Cols+1] = GaugeStrip
	}
	scr.Sprites[Mark].On = false
	if hasMark {
		scr.Sprites[Mark] = Sprite{On: true, Left: 9, Top: MarkTop(mark), Tint: Red, Art: MarkArt}
	}
}
