package apple2

// The swing gauge: a column at the picture's left edge, two hi-res bytes
// (fourteen dots) or seven double hi-res pixels wide. A row of it is one of
// a few kinds, in the colour of its zone; the gauge's bytes are its own, so
// in hi-res each zone has its palette bit.
const (
	GaugeEmpty  = iota // the two rails
	GaugeFill          // the rails, the zone's colour between
	GaugeTick          // the rails and a white dash: a tenth of the power
	GaugeLine          // white across: the line, 50%, 100%, the falling mark
	GaugeHatchA        // the zones over and under: their colour, hatched
	GaugeHatchB
	GaugeKinds
)

// The gauge's zones, top to bottom.
const (
	ZoneOver  = iota // past 100%: orange
	ZoneSwing        // green
	ZoneUnder        // under the line, where the mark is caught late: blue
	GaugeZones
)

// GaugeHGR is a row of the gauge in hi-res: its two bytes.
func GaugeHGR(zone, kind int) [2]byte {
	var dots [14]bool
	rail := func() { dots[0], dots[1], dots[12], dots[13] = true, true, true, true }
	// the zone's colour is a dot of each pixel: green and orange the odd
	// one, blue the even
	col := func(px int) {
		if zone == ZoneUnder {
			dots[2*px] = true
		} else {
			dots[2*px+1] = true
		}
	}
	switch kind {
	case GaugeEmpty:
		rail()
	case GaugeFill:
		rail()
		for px := 1; px <= 5; px++ {
			col(px)
		}
	case GaugeTick:
		rail()
		for d := 4; d <= 9; d++ {
			dots[d] = true
		}
	case GaugeLine:
		for d := range dots {
			dots[d] = true
		}
	case GaugeHatchA:
		rail()
		col(1)
		col(3)
		col(5)
	case GaugeHatchB:
		rail()
		col(2)
		col(4)
	}
	var b [2]byte
	for d, on := range dots {
		if on {
			b[d/7] |= 1 << (d % 7)
		}
	}
	if zone != ZoneSwing {
		b[0] |= 0x80
		b[1] |= 0x80
	}
	return b
}

// GaugeDHGR is a row of the gauge in double hi-res: the bytes of its seven
// pixels, auxiliary, main, auxiliary, main.
func GaugeDHGR(zone, kind int) [4]byte {
	ink := [GaugeZones]uint8{Orange, Green, MediumBlue}[zone]
	px := [7]uint8{}
	rail := func() { px[0], px[6] = White, White }
	switch kind {
	case GaugeEmpty:
		rail()
	case GaugeFill:
		rail()
		for i := 1; i <= 5; i++ {
			px[i] = ink
		}
	case GaugeTick:
		rail()
		px[2], px[3], px[4] = White, White, White
	case GaugeLine:
		for i := range px {
			px[i] = White
		}
	case GaugeHatchA:
		rail()
		px[1], px[3], px[5] = ink, ink, ink
	case GaugeHatchB:
		rail()
		px[2], px[4] = ink, ink
	}
	aux, main := make([]byte, 2), make([]byte, 2)
	for i, v := range px {
		DHGRPlot(aux, main, 2, i, 0, v)
	}
	return [4]byte{aux[0], main[0], aux[1], main[1]}
}

// LineAddr is where screen line y's bytes begin in a hi-res page at $2000.
func LineAddr(y int) int {
	return 0x2000 + (y&7)<<10 + (y>>3&7)<<7 + (y>>6)*40
}

// DHGRFillByte is byte k (of the row's eighty, auxiliary first) of a row
// all of class c; the client's table is these for y&1 and k&7.
func DHGRFillByte(c uint8, y, k int) byte {
	var b byte
	for i := 0; i < 7; i++ {
		d := 7*k + i
		if DHGRColour(c, d/4, y)>>(3-d%4)&1 != 0 {
			b |= 1 << i
		}
	}
	return b
}

// DHGRColourByte is byte k of a row all of colour v.
func DHGRColourByte(v uint8, k int) byte {
	var b byte
	for i := 0; i < 7; i++ {
		if v>>(3-(7*k+i)%4)&1 != 0 {
			b |= 1 << i
		}
	}
	return b
}
