package osi

import "math/bits"

// What the client draws over the picture. A thing takes the cells it is
// in, in their own hue, so no box of another colour stands round it: over
// a dim cell it is bright, over a bright one it is the dim (or the black).

func (scr *Screen) pic(row, col int) *Cell {
	if row < 0 || row >= scr.Shape.PicRws || col < 0 || col >= scr.Shape.Cols {
		return nil
	}
	return &scr.Want[(scr.Shape.PicRow+row)*scr.Shape.Cols+col]
}

// Most says whether a character is a block with more of its dots set than
// not.
func Most(glyph uint8) bool {
	set := 0
	for _, line := range blocks[glyph] {
		set += bits.OnesCount8(line)
	}
	return set > 32
}

func (scr *Screen) over(row, col int, glyph uint8) {
	spot := scr.pic(row, col)
	if spot == nil {
		return
	}
	hue := spot.Hue
	if Most(spot.Glyph) && scr.Color {
		hue ^= Invert
	}
	*spot = Cell{glyph, hue}
}

// Ball puts the ball at pixel x, y of the picture, white: a disc when it
// is near, else the part of its cell it is in.
func (scr *Screen) Ball(xpos, ypos, size int) {
	if xpos < 0 || ypos < 0 {
		return
	}
	glyph := uint8(0xE8)
	if scr.Shape.Cols == 48 {
		glyph = 0xAB
	}
	if size < 2 {
		quarter := [4]uint8{0xA8, 0xA6, 0xA7, 0xA5}
		right := 0
		if scr.Shape.CellW > 1 {
			right = xpos % scr.Shape.CellW * 2 / scr.Shape.CellW
		} else {
			quarter = [4]uint8{0xAC, 0xAC, 0xAB, 0xAB} // (a middle one, top or bottom)
		}
		glyph = quarter[ypos%scr.Shape.CellH*2/scr.Shape.CellH*2+right]
	}
	if spot := scr.pic(ypos/scr.Shape.CellH, xpos/scr.Shape.CellW); spot != nil {
		*spot = Cell{glyph, Plain}
	}
}

// Pin puts the pin with its foot at pixel x, y, `tall` pixels high: the
// pole a line in its cells, the flag red beside its top.
func (scr *Screen) Pin(xpos, ypos, tall int) {
	if tall <= 0 {
		return
	}
	col, low := xpos/scr.Shape.CellW, ypos/scr.Shape.CellH
	top := max(0, (ypos-tall+1)/scr.Shape.CellH)
	if top == low && top > 0 {
		top--
	}
	for row := top; row <= low; row++ {
		scr.over(row, col, 0x8B)
	}
	if spot := scr.pic(top, col+1); spot != nil {
		*spot = Cell{0x9B, Plain}
		if scr.Color {
			spot.Hue = Red
		}
	}
}

// Aim puts the aim mark, an arrow down over row `row` of pixels, at x
// quarter pixels.
func (scr *Screen) Aim(quarters, row int) {
	scr.over(max(0, row/scr.Shape.CellH-1), quarters/4/scr.Shape.CellW, 0x14)
}

// The golfer's five poses: at the ball, half way back, at the top, through
// the ball, the finish. In the 24x24's cells he is blocks, two by two in a
// character; in the 48x12's narrow ones he is put together from whole
// characters: halves for the legs, slopes for the arms, lines for the club.
var golferArt = [5][]string{
	{"..##....", "..##....", ".###....", ".####...", ".##.##..", ".##...#.", ".#.#..#.", ".#.#...#"},
	{"..##....", "..##....", "####....", "#.##....", "..##....", "..##....", ".#.#....", ".#.#...."},
	{"#.##....", "#.##....", ".###....", "..##....", "..##....", "..##....", ".#.#....", ".#.#...."},
	{"..##....", "..##....", ".###....", ".####...", ".##.##..", ".##..##.", ".#.#...#", ".#.#...."},
	{"..##.#..", "..###...", "..##....", "..##....", "..##....", "..##....", ".#.#....", ".#..#..."},
}

var golferTall = [5][3][6]uint8{
	{{0, 0, 0x96, 0, 0, 0}, {0, 0x9D, Full, 0xB2, 0, 0}, {0, 0x9D, 0x9D, 0, 0xC5, 0xC6}},
	{{0, 0, 0x96, 0, 0, 0}, {0x86, 0xB1, Full, 0, 0, 0}, {0, 0x9D, 0x9D, 0, 0, 0}},
	{{0, 0xBE, 0x96, 0, 0, 0}, {0, 0x9D, Full, 0, 0, 0}, {0, 0x9D, 0x9D, 0, 0, 0}},
	{{0, 0, 0x96, 0, 0, 0}, {0, 0x9D, Full, 0xAF, 0xBE, 0}, {0, 0x9D, 0x9D, 0, 0, 0xC5}},
	{{0, 0, 0x96, 0xBD, 0, 0}, {0, 0x9D, Full, 0, 0, 0}, {0, 0xB0, 0x9D, 0, 0, 0}},
}

// Golfer is a pose's characters, row by row, 0 where he is not; and the
// same for a white cell on a machine with no 630, where he is black.
func (sh *Shape) Golfer(pose int) (rows, cols int, glyphs, negs []uint8) {
	if sh.Cols == 48 {
		rows, cols = 3, 6
		for _, line := range golferTall[pose] {
			for _, glyph := range line {
				glyphs = append(glyphs, glyph)
				negs = append(negs, negative(glyph))
			}
		}
		return
	}
	rows, cols = 4, 4
	art := golferArt[pose]
	for cell := 0; cell < rows*cols; cell++ {
		var pat uint64
		for dot := 0; dot < 4; dot++ {
			pat = pat<<1 | uint64(b2u(art[cell/cols*2+dot/2][cell%cols*2+dot%2] == '#'))
		}
		if pat == 0 {
			glyphs, negs = append(glyphs, 0), append(negs, 0)
			continue
		}
		glyph, _ := Nearest(pat, 2, 2)
		neg, _ := Nearest(pat^15, 2, 2)
		glyphs, negs = append(glyphs, glyph), append(negs, neg)
	}
	return
}

// negative is the character nearest a block's other dots (a line has none:
// itself).
func negative(glyph uint8) uint8 {
	dots, ok := blocks[glyph]
	if glyph == 0 || !ok {
		return glyph
	}
	var pat uint64
	for _, line := range dots {
		pat = pat<<8 | uint64(^line)
	}
	out, _ := Nearest(pat, 8, 8)
	return out
}

// Man puts the golfer, in a pose, by a ball at pixel x, y: his feet on its
// row, the ball in the column after his box.
func (scr *Screen) Man(pose, xpos, ypos int) {
	if pose < 0 || pose > 4 || xpos < 0 {
		return
	}
	rows, cols, glyphs, negs := scr.Shape.Golfer(pose)
	for idx, glyph := range glyphs {
		if glyph == 0 {
			continue
		}
		row, col := ypos/scr.Shape.CellH-rows+1+idx/cols, xpos/scr.Shape.CellW-cols+idx%cols
		if spot := scr.pic(row, col); spot != nil && !scr.Color && spot.Glyph == Full {
			glyph = negs[idx]
		}
		scr.over(row, col, glyph)
	}
}

// The swing gauge: two columns at the picture's left, the bar and the
// ticks with the falling mark. The ROM fills a character by eighths, so
// the gauge moves in eighths of a row: 90 of the game's rows (the line to
// 100%) are 12 characters on the 24x24 screen and 6 on the 48x12.
const (
	GaugeFull, GaugeTop, GaugeLow = 90, 99, 30 // the game's (view.h)
	NoMark                        = -1 << 15
)

var fromLow = [9]uint8{Blank, 0x80, 0x90, 0x96, 0x9A, 0x9E, 0x9F, 0xA0, Full}

// GaugeRows is the gauge's characters from the line to 100%, those under
// the line, and the picture's row whose top edge the line is.
func (sh *Shape) GaugeRows() (tall, under, base int) {
	if sh.Rows == 12 {
		return 6, 2, sh.PicRws - 2
	}
	return 12, 4, sh.PicRws - 4
}

// Eighths is how many eighths of a character the game's rows over the
// line are, rounded down.
func (sh *Shape) Eighths(units int) int {
	tall, _, _ := sh.GaugeRows()
	return (units+GaugeFull)*tall*8/GaugeFull - tall*8
}

// Gauge draws it filled `level` rows over the line, its mark at `mark`.
func (scr *Screen) Gauge(level, mark int) {
	tall, under, base := scr.Shape.GaugeRows()
	eighths := scr.Shape.Eighths
	zone := func(row int) uint8 {
		switch {
		case !scr.Color:
			return Plain
		case row < 0:
			return Yellow
		case row >= tall:
			return Red
		}
		return Green
	}
	fillTo := eighths(level)
	for row := -under; row <= tall; row++ {
		full := min(8, max(0, fillTo-row*8))
		if row < 0 {
			full = 0
		}
		glyph := fromLow[full]
		if !scr.Color && full == 0 {
			glyph = Checker
		}
		if spot := scr.pic(base-1-row, 0); spot != nil {
			*spot = Cell{glyph, zone(row)}
		}
		if spot := scr.pic(base-1-row, 1); spot != nil {
			*spot = Cell{Blank, Plain}
		}
	}
	for _, tick := range []int{0, tall / 2, tall} { // the line, a quarter of the power, all of it
		if spot := scr.pic(base-1-tick, 1); spot != nil {
			*spot = Cell{0x80, Plain}
		}
	}
	if mark != NoMark {
		level := eighths(mark)
		row := level >> 3
		if spot := scr.pic(base-1-row, 1); spot != nil {
			*spot = Cell{uint8(0x80 + level&7), Plain}
		}
	}
}
