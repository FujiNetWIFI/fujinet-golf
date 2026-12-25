package o2

import "testing"

// TestShapes: the characters the fitter uses are the chip's own, where its
// character ROM is to be had.
func TestShapes(t *testing.T) {
	made := map[uint8][8]uint8{}
	for num, bits := range shapes {
		made[num] = bits
	}
	if err := Charset(); err != nil {
		t.Skip(err)
	}
	for num, bits := range made {
		if got := Glyph(num); got != bits {
			t.Errorf("glyph %d is % X, made % X", num, got, bits)
		}
	}
	font = nil
}

// TestColorReg: the colour register and back.
func TestColorReg(t *testing.T) {
	for back := uint8(0); back < 8; back++ {
		for grid := uint8(0); grid < 16; grid++ {
			if one, two := ColorInks(ColorReg(back, grid)); one != back || two != grid {
				t.Fatalf("%d on %d came back %d on %d", grid, back, two, one)
			}
		}
	}
	// (the chip's order: blue 1, green 2, red 4)
	if got := ColorReg(DimBlue, Red); got != 0x08|0x44 {
		t.Fatalf("red on dim blue is %02X", got)
	}
}

// TestGauge: the gauge's characters never overlap, whatever it is filled
// to, stay inside its place, and only ever fill upward.
func TestGauge(t *testing.T) {
	was := 0
	for level := 0; level <= GaugeMax; level++ {
		var busy [PicH]int
		lit := 0
		for num, ch := range Gauge(level) {
			if ch.Y&1 != 0 || ch.Lines() <= 0 || ch.Y < GaugeTop || ch.Y+ch.Lines()-1 > GaugeEnd {
				t.Fatalf("level %d: character %d is %+v", level, num, ch)
			}
			for row := ch.Y; row < ch.Y+ch.Lines(); row++ {
				if busy[row]++; busy[row] > 1 {
					t.Fatalf("level %d: two characters on row %d", level, row)
				}
			}
			if ch.Glyph == GBlock && ch.Ink == Green {
				lit += ch.Lines()
			}
		}
		if want := GaugeLine - GaugeRow(min(level, GaugeFull))&^1; lit != want {
			t.Fatalf("level %d: %d lines lit, not %d", level, lit, want)
		}
		if lit < was {
			t.Fatalf("level %d: the gauge falls", level)
		}
		was = lit
	}
	if GaugeRow(GaugeMax) != GaugeTop || GaugeRow(-GaugeLow) != GaugeEnd+1 || GaugeRow(0) != GaugeLine {
		t.Fatalf("the gauge's ends: %d, %d, %d", GaugeRow(GaugeMax), GaugeRow(0), GaugeRow(-GaugeLow))
	}
}
