package apple2gs

import "fujigolf/internal/ibmpc"

// What moves, in the slots every palette has the same: the shapes are the
// IBM PC's (internal/ibmpc), whose picture is this size.

// Dot sets the picture's pixel.
func (scr *Screen) Dot(col, row int, val uint8) {
	if col >= 0 && col < Wide && row >= 0 && row < PicH {
		scr.Val[row*Wide+col] = val
	}
}

func (scr *Screen) box(col, row, wide, high int, val uint8) {
	for dy := 0; dy < high; dy++ {
		for dx := 0; dx < wide; dx++ {
			scr.Dot(col+dx, row+dy, val)
		}
	}
}

// Ball draws the ball, its foot on row, with the dark round it.
func (scr *Screen) Ball(col, row, size int) {
	wide := ibmpc.BallW(size)
	scr.box(col, row-size, wide, size+2, Black)
	scr.box(col-1, row+1-size, wide+2, size, Black)
	scr.box(col, row+1-size, wide, size, White)
}

// Pin draws the pin, its foot at col, row.
func (scr *Screen) Pin(col, row, high int) {
	if high <= 0 {
		return
	}
	scr.box(col+ibmpc.PoleW, row+1-high, 1, high, Black)
	scr.box(col, row+1-high, ibmpc.PoleW, high, White)
	wide, rows := ibmpc.FlagSize(high)
	scr.box(col+ibmpc.PoleW, row+1-high, wide, rows, Red)
}

// Aim draws the aim mark over its row.
func (scr *Screen) Aim(col, row int) {
	scr.box(col-2, row-5, 5, 5, Black)
	scr.box(col-1, row-5, 3, 5, White)
}

// Wear is the golfer's colours: for each part its light, middle and dark,
// each two slots, checked (the same twice: one colour).
var Wear = [ibmpc.GRegions][3][2]uint8{
	ibmpc.GEdge:     {{Black, Black}, {Black, Black}, {Black, Black}},
	ibmpc.GCap:      {{White, White}, {White, White}, {White, Skin}},
	ibmpc.GSkin:     {{White, Skin}, {Skin, Skin}, {Skin, Brown}},
	ibmpc.GShirt:    {{Red, Red}, {Red, Red}, {Red, Black}},
	ibmpc.GTrouser:  {{Blue, Blue}, {Blue, Black}, {Black, Black}},
	ibmpc.GShoe:     {{White, White}, {White, White}, {White, Black}},
	ibmpc.GShaft:    {{White, White}, {White, White}, {White, White}},
	ibmpc.GClubHead: {{White, White}, {White, White}, {White, White}},
}

// golferTone is which of a part's three tones VGA's colour of it is.
func golferTone(part, dac uint8) int {
	tone := 1
	for idx, val := range ibmpc.VGAWear[part] {
		if val == dac {
			tone = idx
		}
	}
	return tone
}

// GolferPix is pose's pixels, and which are his.
func GolferPix(pose int) (val [ibmpc.GolferH][ibmpc.GolferW]uint8, his [ibmpc.GolferH][ibmpc.GolferW]bool) {
	parts := ibmpc.Golfer(pose)
	tones, _ := ibmpc.Mode{Ver: ibmpc.VGA}.GolferPix(pose)
	for row := range val {
		for col := range val[row] {
			part := parts[row][col]
			if part == ibmpc.GClear {
				continue
			}
			val[row][col], his[row][col] = Wear[part][golferTone(part, tones[row][col])][(row+col)&1], true
		}
	}
	return val, his
}

// Golfer draws him in that pose, the ball at col, row.
func (scr *Screen) Golfer(pose, col, row int) {
	val, his := GolferPix(pose)
	for dy := range val {
		for dx := range val[dy] {
			if his[dy][dx] {
				scr.Dot(col-ibmpc.GolferDX+dx, row-ibmpc.GolferDY+dy, val[dy][dx])
			}
		}
	}
}

// ZoneSlot is the gauge's zones': over the full swing, the swing, under
// the line.
var ZoneSlot = [ibmpc.GaugeZones]uint8{Red, Lime, Blue}

// GaugeRow is the slots of a row of the gauge of that zone and kind
// (ibmpc.GaugeAt).
func GaugeRow(zone, kind int) [ibmpc.GaugeW]uint8 {
	row := ibmpc.Mode{Ver: ibmpc.VGA}.GaugeRow(zone, kind)
	pc := ibmpc.VGAThings
	for idx, val := range row {
		switch val {
		case pc.Zone[zone]:
			row[idx] = ZoneSlot[zone]
		case pc.Rail, pc.Tick:
			row[idx] = White
		default:
			row[idx] = Black
		}
	}
	return row
}

// Gauge draws the swing gauge filled to level rows; mark is the falling
// mark's row over the line (-128: none).
func (scr *Screen) Gauge(level, mark int) {
	for high := -ibmpc.BarLow; high <= ibmpc.BarMax; high++ {
		zone, kind := ibmpc.GaugeAt(high, level)
		if high == mark {
			if high > 0 && high <= level {
				zone, kind = ibmpc.ZoneSwing, ibmpc.GaugeEmpty
			} else {
				kind = ibmpc.GaugeLine
			}
		}
		for idx, val := range GaugeRow(zone, kind) {
			scr.Dot(ibmpc.GaugeX+idx, ibmpc.BarZero-high, val)
		}
	}
}
