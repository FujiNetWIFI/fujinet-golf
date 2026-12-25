package o2

// What the client keeps of a screen (src/o2, the cartridge's fixed half):
// bytes that its interrupts write into the chip as they are.
type Tables struct {
	First   []uint8 // BAND0: the counter's first load, row 0's colours; its grid
	Bands   []uint8 // BANDS: 4 bytes a change on the way down (band.inc)
	Loads   []uint8 // LOADS: the grid's ten columns, a load each
	Singles []uint8 // SINGLES: the picture's, then the gauge's five
	Quads   []uint8 // QUADS
	Words   [WordRows][]uint8
	Sprites []uint8 // SPRTAB: Y, X, attribute
	PinBits []uint8
	Arrow   []uint8     // Y, X, attribute, its shape
	Shapes  [3][8]uint8 // the ball, the mark, the golfer
}

// The client's places and numbers (equ.inc).
const (
	bandEnd = 1 // the picture's end: the words' first row
	bandRow = 2 // ...their second
	sprOff  = 0xF8
	EndLine = PicLine + PicH
	RowLine = PicLine + 14 // + WordTop[0]: the line the second row's writes begin at
)

// Regs is a sprite's Y, X and attribute.
func (thing Sprite) Regs() [3]uint8 {
	if !thing.On {
		return [3]uint8{sprOff, 0, 0}
	}
	attr := thing.Ink & 7 << 3
	if thing.Big {
		attr |= 4
	}
	return [3]uint8{uint8(thing.Y + PicLine), uint8(thing.X + PicX), attr}
}

// hidden is a character that shows nothing.
func hidden() [4]uint8 { return Char{X: 0, Y: 0, Glyph: GBlank, Ink: White}.Regs() }

// Tables is a screen as the client keeps it; loads is the low byte of
// LOADS, pal says that the console is a PAL one (its counter is a line
// ahead).
func (scr *Screen) Tables(loads int, pal bool) *Tables {
	tab := &Tables{}
	bands := scr.Pic.Bands
	if scr.Up {
		bands = Gutter(bands)
	}
	line := func(num int) int {
		if num < len(bands) {
			return PicLine + bands[num].Row
		}
		return EndLine
	}
	first := 1 - line(1)
	if pal {
		first--
	}
	tab.First = append([]uint8{uint8(first), ColorReg(bands[0].Back, bands[0].Grid)}, bands[0].Cols[:]...)
	for num, band := range bands {
		if num == 0 {
			continue
		}
		arm, shown := uint8(line(num)-line(num+1)), ColorReg(band.Back, band.Grid)
		if band.Load { // (hidden while it is loaded, in the background's own colour)
			tab.Bands = append(tab.Bands, arm, ColorReg(band.Back, band.Back), shown, uint8(loads+len(tab.Loads)))
			tab.Loads = append(tab.Loads, band.Cols[:]...)
		} else {
			tab.Bands = append(tab.Bands, arm, shown, 0, 0)
		}
	}
	tab.Bands = append(tab.Bands, uint8(EndLine-RowLine-WordTop[0]), 0, bandEnd, 0, 0, 0, bandRow, 0)

	most := MaxSingles
	if len(scr.Pic.Singles) > most {
		most = MapSingles
	}
	for num := 0; num < most; num++ {
		regs := hidden()
		if num < len(scr.Pic.Singles) {
			regs = scr.Pic.Singles[num].Regs()
		}
		tab.Singles = append(tab.Singles, regs[:]...)
	}
	if most == MaxSingles {
		for _, ch := range Gauge(scr.Level) {
			regs := ch.Regs()
			if !scr.Up {
				regs = hidden()
			}
			tab.Singles = append(tab.Singles, regs[:]...)
		}
	}
	for num := 0; num < MaxQuads; num++ {
		qd := Quad{}
		for at := range qd.At {
			qd.At[at] = Char{Glyph: GBlank, Ink: White}
		}
		if num < len(scr.Pic.Quads) {
			qd = scr.Pic.Quads[num]
		}
		regs := qd.Regs()
		tab.Quads = append(tab.Quads, regs[:]...)
	}
	for row := range scr.Words {
		for _, col := range [4]int{0, 1, 8, 9} {
			qd := Quad{X: WordLeft + 8*col, Y: WordTop[row]}
			for at := range qd.At {
				letter := scr.Words[row][col+2*at]
				qd.At[at] = Char{Y: qd.Y, Glyph: letter.Glyph, Ink: letter.Ink}
			}
			regs := qd.Regs()
			tab.Words[row] = append(tab.Words[row], regs[:]...)
		}
	}
	for _, thing := range scr.Sprites {
		regs := thing.Regs()
		tab.Sprites = append(tab.Sprites, regs[:]...)
	}
	tab.PinBits = append(tab.PinBits, scr.Sprites[SpFlag].Bits[:]...)
	regs := scr.Arrow.Regs()
	tab.Arrow = append(append(tab.Arrow, regs[:]...), scr.Arrow.Bits[:]...)
	tab.Shapes = [3][8]uint8{scr.Sprites[SpBall].Bits, scr.Sprites[SpMark].Bits, scr.Sprites[SpGolfer].Bits}
	return tab
}
